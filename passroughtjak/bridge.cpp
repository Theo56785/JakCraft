#include "ipc.h"
#include "actions.h"
#include "bridge.h"
#include "shader.h"
#include "game/graphics/opengl_renderer/background/background_common.h"

namespace jakcraft {
namespace {
constexpr float deg=57.2957795f;
struct Camera {
 float eye[3],feet[3],basis[9],sx,sy,A,B,C,yaw,pitch,roll;
 bool valid=false;
} cam{};
struct State {
 GLint draw,read,viewport[4],program,vao,active,tex[4],sampler[4],blend[6],pbo,unpack[4];
 GLboolean color[4];
 GLenum caps[7]={GL_BLEND,GL_DEPTH_TEST,GL_SCISSOR_TEST,GL_STENCIL_TEST,GL_CULL_FACE,GL_FRAMEBUFFER_SRGB,GL_COLOR_LOGIC_OP};
 GLboolean on[7];
 GLenum params[4]={GL_UNPACK_ALIGNMENT,GL_UNPACK_ROW_LENGTH,GL_UNPACK_SKIP_PIXELS,GL_UNPACK_SKIP_ROWS};
 State(){
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
  glGetIntegerv(GL_VIEWPORT,viewport);
  glGetIntegerv(GL_CURRENT_PROGRAM,&program);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
  glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
  glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&pbo);
  glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
  glGetBooleanv(GL_COLOR_WRITEMASK,color);
  glColorMask(1,1,1,1);
  for(int i=0;i<4;i++){
   glGetIntegerv(params[i],unpack+i);glPixelStorei(params[i],i?0:4);
   glActiveTexture(GL_TEXTURE0+i);
   glGetIntegerv(GL_TEXTURE_BINDING_2D,tex+i);
   glGetIntegerv(GL_SAMPLER_BINDING,sampler+i);
   glBindSampler(i,0);
  }
  GLenum terms[]={GL_BLEND_SRC_RGB,GL_BLEND_DST_RGB,GL_BLEND_SRC_ALPHA,GL_BLEND_DST_ALPHA,GL_BLEND_EQUATION_RGB,GL_BLEND_EQUATION_ALPHA};
  for(int i=0;i<6;i++)glGetIntegerv(terms[i],blend+i);
  for(int i=0;i<7;i++){on[i]=glIsEnabled(caps[i]);glDisable(caps[i]);}
 }
 ~State(){
  for(int i=0;i<7;i++){if(on[i])glEnable(caps[i]);else glDisable(caps[i]);}
  glBlendFuncSeparate(blend[0],blend[1],blend[2],blend[3]);
  glBlendEquationSeparate(blend[4],blend[5]);
  glColorMask(color[0],color[1],color[2],color[3]);
  for(int i=0;i<4;i++){
   glPixelStorei(params[i],unpack[i]);glActiveTexture(GL_TEXTURE0+i);
   glBindTexture(GL_TEXTURE_2D,tex[i]);glBindSampler(i,sampler[i]);
  }
  glBindBuffer(GL_PIXEL_UNPACK_BUFFER,pbo);
  glActiveTexture(active);glUseProgram(program);glBindVertexArray(vao);
  glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);glBindFramebuffer(GL_READ_FRAMEBUFFER,read);
 }
};
struct Renderer {
 GLuint prog=0,vao=0,fb=0,tex[4]{};
 int w=0,h=0,mw=0,mh=0;
 GLint loc(const char* name){return glGetUniformLocation(prog,name);}
 void release(){
  if(prog)glDeleteProgram(prog);
  glDeleteFramebuffers(1,&fb);glDeleteVertexArrays(1,&vao);glDeleteTextures(4,tex);
  *this={};
 }
 bool init(){
  if(prog)return true;
  prog=glCreateProgram();
  for(auto kind:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}){
   auto sh=glCreateShader(kind);
   auto src=kind==GL_VERTEX_SHADER?vertex:fragment;
   glShaderSource(sh,1,&src,nullptr);glCompileShader(sh);
   GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
   if(!ok){char log[2048]{};glGetShaderInfoLog(sh,sizeof log,nullptr,log);fprintf(stderr,"JakCraft GLSL: %s\n",log);glDeleteShader(sh);release();return false;}
   glAttachShader(prog,sh);glDeleteShader(sh);
  }
  glLinkProgram(prog);
  GLint ok;glGetProgramiv(prog,GL_LINK_STATUS,&ok);
  if(!ok){char log[2048]{};glGetProgramInfoLog(prog,sizeof log,nullptr,log);fprintf(stderr,"JakCraft link: %s\n",log);release();return false;}
  glGenFramebuffers(1,&fb);glGenVertexArrays(1,&vao);glGenTextures(4,tex);
  return true;
 }
 void render(GLuint target,int width,int height,const Image& im,bool fresh){
  State saved;
  if(!init())return;
  glUseProgram(prog);glBindVertexArray(vao);
  const Slot& s=im.s;
  const char* names[]={"world","depthMC","hud","depthJak"};
  for(int i=0;i<4;i++){
   glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,tex[i]);
   glUniform1i(loc(names[i]),i);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
   if(i==3)break;
   GLenum fmt=i==1?GL_RED:GL_RGBA, type=i==1?GL_FLOAT:GL_UNSIGNED_BYTE;
   if(mw!=s.w || mh!=s.h)glTexImage2D(GL_TEXTURE_2D,0,i==1?GL_R32F:GL_RGBA8,s.w,s.h,0,fmt,type,nullptr);
   if(fresh || mw!=s.w || mh!=s.h)
     glTexSubImage2D(GL_TEXTURE_2D,0,0,0,s.w,s.h,fmt,type,im.bytes.data()+size_t(i)*s.w*s.h*4);
  }
  mw=s.w;mh=s.h;
  glBindFramebuffer(GL_FRAMEBUFFER,fb);
  if(w!=width||h!=height){
   glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH24_STENCIL8,width,height,0,GL_DEPTH_STENCIL,GL_UNSIGNED_INT_24_8,nullptr);
   glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,tex[3],0);
   glReadBuffer(GL_NONE);glDrawBuffer(GL_NONE);
   if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return;
   w=width;h=height;
  }
  glBindFramebuffer(GL_READ_FRAMEBUFFER,target);
  glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
  glBindFramebuffer(GL_FRAMEBUFFER,target);glViewport(0,0,w,h);
  glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
  glUniform4f(loc("planes"),s.nearZ,s.farZ,(s.flags&4)?1.f:0.f,tanf(s.fov/(2*deg)));
  glUniform4f(loc("projection"),cam.A,cam.B,cam.C,
      std::max(.1f,(cam.feet[0]-cam.eye[0])*cam.basis[6]+(cam.feet[1]+.9f-cam.eye[1])*cam.basis[7]+
                     (cam.feet[2]-cam.eye[2])*cam.basis[8]));
  glUniform2f(loc("slope"),cam.sx,cam.sy);
  glUniform1i(loc("glide"),tick(34,nullptr,nullptr));
  glUniform3f(loc("angles"),s.yaw,s.pitch,s.roll);
  glUniform3f(loc("delta"),float(cam.eye[0]-s.eye[0]),float(cam.eye[1]-s.eye[1]),float(cam.eye[2]-s.eye[2]));
  glUniformMatrix3fv(loc("hostBasis"),1,GL_FALSE,cam.basis);
  glDrawArrays(GL_TRIANGLES,0,3);
 }
} renderer;
bool enabled=false,anchor=false;
float offset[3]{};
bool linked=false;
int64_t id=0,first=0;
Image frame;
Link& connection(){
 static Link link;
 return link;
}
}
void beginFrame(){
 // The fallback packet is optional. Never reuse an earlier frame's camera.
 cam.valid=false;
}
bool canCapture(){
 return enabled && tick(26,nullptr,nullptr)!=0;
}
void capture(const GoalBackgroundCameraData& d){
 cam.valid=false;
 const int ready=enabled?tick(26,nullptr,nullptr):0;
 if(!ready || d.itimes[1][0]!=0x4a434654)return;
 float feet[4];memcpy(feet,d.itimes[0].data(),16);
 for(int i=0;i<3;i++)if(!std::isfinite(feet[i])||!std::isfinite(d.trans[i]))return;

 if(!anchor || ready==1){
  for(int i=0;i<3;i++)offset[i]=(i==1?64.f:0.f)-feet[i]/unit;
  origin(offset);
  anchor=true;
 }
 const auto& p=d.perspective;
 float fog=d.fog[0];
 cam.C=p[2][3];
 cam.A=fog*p[2][2]/8388608.f+(d.hvdf_off[2]/8388608.f-1)*cam.C;
 cam.B=fog*p[3][2]/8388608.f/unit;
 cam.sx=fabsf(cam.C*256/(fog*p[0][0]));
 cam.sy=fabsf(cam.C*208/(fog*p[1][1]));
 if(!(cam.sx>0 && cam.sx<100 && cam.sy>0 && cam.sy<100))return;
 for(int i=0;i<3;i++){
  cam.eye[i]=d.trans[i]/unit+offset[i];cam.feet[i]=feet[i]/unit+offset[i];
  cam.basis[i]=copysignf(1,fog*p[0][0])*-d.rot[i][0];
  cam.basis[i+3]=copysignf(1,fog*p[1][1])*d.rot[i][1];
  cam.basis[i+6]=-copysignf(1,cam.C)*d.rot[i][2];
 }
 auto b=cam.basis;
 cam.yaw=atan2f(-b[6],b[8])*deg;
 cam.pitch=-asinf(std::clamp(b[7],-1.f,1.f))*deg;
 cam.roll=atan2f(b[1],b[4])*deg;
 cam.valid=std::isfinite(cam.yaw+cam.pitch+cam.roll+cam.A+cam.B);
}
bool prepareDraw(){
 static bool wasDown=false,wasLevel=false;
 DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
 bool down=pid==GetCurrentProcessId() && (GetAsyncKeyState(VK_F7)&0x8000);
 if(down&&!wasDown){
  enabled=!enabled;anchor=false;frame.received=0;first=id+1;cam.valid=false;
  if(!enabled)renderer.release();
  fprintf(stderr,"JakCraft %s\n",enabled?"ON":"OFF");
 }
 wasDown=down;
 controls(enabled,pid==GetCurrentProcessId());
 const bool live=canCapture();
 if(linked!=live && (!live || cam.valid)){
   // Create the IPC worker only after a marked gameplay packet.
   connection().toggle();
   linked=live;
   first=id+1;
   frame.received=0;
 }
 if(!live || !cam.valid){wasLevel=false;return false;}
 const bool level=enabled && pid==GetCurrentProcessId() && (GetAsyncKeyState(VK_F8)&0x8000);
 if(level && !wasLevel && cam.valid){
   // Snap the feet to the nearest block boundary without moving X/Z.
   float shift=roundf(cam.feet[1])-cam.feet[1];
   offset[1]+=shift;
   cam.feet[1]+=shift;
   cam.eye[1]+=shift;
   first=id+1;
   frame.received=0;
   origin(offset);
 }
 wasLevel=level;
 return true;
}
void draw(unsigned framebuffer,int width,int height,int samples){
 if(!cam.valid || !canCapture() || width<=0 || height<=0)return;
 float mode[4];
 if(!tick(29,mode,nullptr)){anchor=false;return;}
 static int session=-1;
 static bool wasFP=false;
 const bool fp=mode[2]!=0;
 if(session!=int(mode[0]) || wasFP!=fp){
   session=int(mode[0]);wasFP=fp;
   first=id+1;frame.received=0;
 }
 cam.valid=false;
 char msg[768];
 auto f=cam.feet;
 tick(9,cam.basis+6,f);
 float p[3]={cam.eye[0],cam.eye[1],cam.eye[2]};
 // Keep the same eye on both sides, including the shortened F5 orbit near walls.
 snprintf(msg,sizeof msg,R"({"t":"cam","f":%lld,"p":[%.6f,%.6f,%.6f],"r":[%.5f,%.5f,%.5f],"fov":%.5f,"pl":[%.6f,%.6f,%.6f],"fp":%s,"h":%.5f,"walk":%s,"session":%d,"move":%d})",
  static_cast<long long>(++id),p[0],p[1],p[2],cam.yaw,cam.pitch,cam.roll,2*atanf(std::max(cam.sy,cam.sx*height/std::max(1,width))*1.15f)*deg,f[0],f[1],f[2],fp?"true":"false",cam.yaw,mode[1]?"true":"false",session,int(mode[3]));
 bool fresh=connection().exchange(msg,frame);
 if(!frame.received || GetTickCount64()-frame.received>900 || frame.s.host<first || frame.s.host>id)return;
 renderer.render(framebuffer,width,height,frame,fresh);
}
}
