#pragma once
namespace jakcraft {
constexpr auto vertex=R"(#version 410 core
out vec2 uv;
void main(){
 uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
 gl_Position=vec4(uv*2.-1.,0.,1.);
})";
constexpr auto fragment=R"(#version 410 core
in vec2 uv;
out vec4 result;
uniform sampler2D world,depthMC,hud,depthJak;
uniform vec4 planes; // near, far, reversed, tan(vfov/2)
uniform vec4 projection; // axial z = B/(ndc*C-A), in block units, w = player depth
uniform vec2 slope;
uniform mat3 hostBasis;
uniform vec3 angles,delta;
uniform int glide;
float linearMC(float d){
 float n=planes.x,f=planes.y;
 if(planes.z>0.5)d=1.-d;
 return d>=1.?1e8:n*f/(f-d*(f-n));
}
vec4 compose(){
 vec2 xy=(uv*2.-1.)*slope;
 vec3 ray=hostBasis*vec3(xy,1.);
 vec3 a=radians(angles);
 vec3 forward=vec3(-sin(a.x)*cos(a.y),-sin(a.y),cos(a.x)*cos(a.y));
 vec3 right=vec3(-cos(a.x),0.,-sin(a.x));
 vec3 up=cross(right,forward);
 right=right*cos(a.z)+up*sin(a.z);
 mat3 view=transpose(mat3(right,cross(right,forward),forward));
 vec3 v=view*ray, origin=view*delta;
 if(v.z<=0.001)return vec4(0);
 float d=texture(depthJak,uv).r;
 float limit=d<=0.?1e8:abs(projection.y/((2.*d-1.)*projection.z-projection.x));
 ivec2 dim=textureSize(depthMC,0);
 vec2 k=vec2(float(dim.y)/float(dim.x),1.)*(0.5/planes.w);
 // MC already translates its chase camera by the interpolated flight pose.
 // Preserve that local framing near Steve even when the last host eye is stale.
 if(glide!=0){
   vec2 localUV=.5+k*v.xy/v.z;
   if(all(greaterThanEqual(localUV,vec2(0))) && all(lessThan(localUV,vec2(1)))){
     float flightZ=linearMC(texture(depthMC,localUV).r)/v.z;
     vec3 rel=vec3(xy,1.)*flightZ;
     if(length(rel.xy)<2.35 && abs(flightZ-projection.w)<2.25 && flightZ<limit+.015)
       return texture(world,localUV);
   }
 }
 vec2 p=vec2(0);
 // A ray at infinity can land on sky when the camera orbits the player.
 for(int seed=0;seed<2;seed++){
 float t=seed==0?projection.w:1e7;
 for(int i=0;i<4;i++){
   vec3 q=origin+v*t;
   if(q.z<planes.x)break;
   p=0.5+k*q.xy/q.z;
   if(any(lessThan(p,vec2(0)))||any(greaterThanEqual(p,vec2(1))))break;
   float z=linearMC(texture(depthMC,p).r);
   float nextT=(z-origin.z)/v.z;
   if(nextT<=0. || z>=1e7)break;
   if(abs(t-nextT)<max(0.025,0.008*t))
     return nextT<limit+0.015?texture(world,p):vec4(0);
   t=nextT;
 }
 }
 return vec4(0);
}
void main(){
 vec4 overlay=texture(hud,uv);
 result=overlay+(1.-overlay.a)*compose();
})";
}
