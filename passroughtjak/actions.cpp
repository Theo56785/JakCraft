#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "actions.h"
#include "third-party/json.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <cstdio>

namespace jakcraft {
namespace {
using Json=nlohmann::json;
using V=std::array<float,3>;
using Cell=std::pair<int,int>;

constexpr int radius=24;
struct Blast {V pos; float size; ULONGLONG time; bool skull=false;};
struct Mob {int id; V pos; float hp=20,maxHp=20;};
struct Game {
 std::mutex lock;
 bool enabled=false,online=false,storm=false,anchored=false,focused=false;
 bool keys[256]{};
 V offset{},player{},steve{};
 bool gliding=false,safe=false,first=true,walk=false,inventory=false;
 ULONGLONG poseTime=0,groundTime=0;
 float eye=1.62f;
 std::vector<std::string> events;
 std::deque<Blast> explosions;
 std::map<int,Blast> fireworks;
 std::vector<Mob> mobs;
 ULONGLONG mobsTime=0;
 std::deque<Cell> urgent,todo,corridor;
 V forward{};
 std::map<Cell,unsigned> sampled;
 std::map<Cell,int> heights;
 unsigned frame=0;
 int retry=0;
 V teleport{}, mouse{};
 bool looking=false;
 float yaw=0.f,pitch=0.f;
 ULONGLONG pearl=0;
 std::vector<int> columns;
 Cell center{1000000,1000000},probe{};
 bool probing=false;
 unsigned generation=0,probeGeneration=0;
 void send(const Json& j){
   if(online && enabled && events.size()<512)events.push_back(j.dump());
 }
 void reset(){
   ++generation;walk=false;gliding=false;poseTime=groundTime=0;eye=1.62f;
   urgent.clear();todo.clear();corridor.clear();sampled.clear();heights.clear();retry=0;pearl=0;columns.clear();probing=false;center={1000000,1000000};
   send({{"t","clear"}});
 }
 void forget(){
   events.clear();explosions.clear();fireworks.clear();mobs.clear();columns.clear();
   std::fill_n(keys,256,false);mouse={};pearl=0;looking=false;
 }
 V mc(const float* v) const {
   return {v[0]/unit+offset[0],v[1]/unit+offset[1],v[2]/unit+offset[2]};
 }
 void schedule(const V& feet){
   ++frame;
   Cell next{int(floorf(feet[0])),int(floorf(feet[2]))};
   if(next==center && frame%15)return;
   if(sampled.size()>8000 || abs(next.first-center.first)>48 || abs(next.second-center.second)>48){
     // A long flight invalidates terrain samples, not player ownership.
     sampled.clear();heights.clear();corridor.clear();probing=false;retry=0;
   }
   center=next;
   urgent.clear();todo.clear();
   for(int r=0;r<=radius;r++)
    for(int x=-r;x<=r;x++)for(int z=-r;z<=r;z++){
      if(std::max(abs(x),abs(z))!=r)continue;
      Cell c{center.first+x,center.second+z};
      auto it=sampled.find(c);
      if(it==sampled.end() || frame-it->second>=(r<3?15u:300u))
        (r<=1?urgent:todo).push_back(c);
    }
 }
 // Before a use action, survey a three-cell strip down the aiming line.
 void aimGround(){
   corridor.clear();
   for(int d=1;d<=64;d++)for(int side:{0,-1,1}){
     Cell c{int(floorf(player[0]+forward[0]*d+forward[2]*side)),
            int(floorf(player[2]+forward[2]*d-forward[0]*side))};
     if(!heights.count(c))corridor.push_back(c);
   }
 }
 void blast(Blast b){
   if(explosions.size()<32)explosions.push_back(b);
 }
 void melee(int op,const float* feet,const float* facing){
   if(GetTickCount64()-mobsTime>500)return;
   V start=mc(feet);
   float reach=op==6?4.f:op==4?3.f:2.7f;
   for(auto& m:mobs){
     float x=m.pos[0]-start[0],z=m.pos[2]-start[2];
     if(fabsf(start[1]-m.pos[1])>2.25f || x*x+z*z>reach*reach)continue;
     if(op==5 && x*facing[0]+z*facing[2]<.35f*sqrtf(x*x+z*z))continue;
     send({{"t","mobdmg"},{"id",m.id},{"d",op==6?10:op==5?6:5}});
   }
 }
 void shoot(int op,const float* point,const float* dir){
   V p=mc(point);
   float norm=sqrtf(dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2]);
   if(!std::isfinite(norm) || norm<.0001f)return;
   for(float x:p)if(!std::isfinite(x) || fabsf(x)>30000000)return;
   // A vanilla arrow has its own collisions. Never apply mobdmg for the same shot.
   int spread=op==10?2:0;
   for(int i=-spread;i<=spread;i++){
     float a=i*.13f,speed=op==10?1.4f:op==12?2.8f:2.2f;
     float x=(dir[0]*cosf(a)-dir[2]*sinf(a))/norm;
     float z=(dir[2]*cosf(a)+dir[0]*sinf(a))/norm;
     float y=dir[1]/norm;
     char cmd[512];
     snprintf(cmd,sizeof cmd,"summon minecraft:%s %.4f %.4f %.4f {Motion:[%.6fd,%.6fd,%.6fd],%s}",
       op==13?"fireball":"arrow",p[0]+x*.55f,p[1]+y*.55f,p[2]+z*.55f,
       x*speed,y*speed,z*speed,op==13?"ExplosionPower:2b":op==12?"damage:1.0d,pickup:0b":"damage:2.0d,pickup:0b");
     send({{"t","cmd"},{"c",cmd}});
   }
 }
};
Game state;
bool valid(V p){
 for(float x:p)if(!std::isfinite(x)||fabsf(x)>30000000)return false;
 return true;
}
#include "battle.inc"
}
void describe(int pid,const char* type,const float* hp){
 std::lock_guard guard(state.lock);
 auto it=battle.actors.find(pid);
 if(!battle.live || it==battle.actors.end())return;
 auto& a=it->second;
 std::string name(type);
 std::replace(name.begin(),name.end(),'-','_');
 if(name=="crimson_guard")name="guard_krimzon";
 a.type=name;
 if(battle.sending)battle.meta.push_back({a.h,name,std::clamp(a.kind==1?a.maxVehicleHP:hp[3],0.f,10000.f)});
}
int actor(int pid,int flags,const float* point,float* result){
 std::lock_guard guard(state.lock);
 if(!state.safe || !state.enabled || !state.anchored || !state.online)return 0;
 if(flags>=64)return battle.event(state,pid,flags,point,result);
 return battle.update(state,pid,flags,point,result);
}
void origin(const float* xyz){
 std::lock_guard guard(state.lock);
 std::copy_n(xyz,3,state.offset.begin());
 battle.stop();state.anchored=true;
 state.explosions.clear();state.fireworks.clear();state.mobs.clear();state.reset();
}
void connected(bool storm){
 std::lock_guard guard(state.lock);
 state.online=true;state.storm=storm;
 state.explosions.clear();state.fireworks.clear();state.mobs.clear();state.reset();
}
void disconnected(){
 std::lock_guard guard(state.lock);
 battle.stop();state.online=false;state.storm=false;state.forget();
}
bool mouseActive(){
 std::lock_guard lock(state.lock);
 return state.enabled && state.safe && state.focused && state.online;
}
void motion(float dx,float dy){
 std::lock_guard lock(state.lock);
 if(state.enabled && state.safe && state.focused && state.online && !state.inventory &&
    std::isfinite(dx) && std::isfinite(dy)){
   state.mouse[0]+=dx;state.mouse[1]+=dy;
 }
}
void button(int code,bool down){
 auto& g=state;
 std::lock_guard lock(g.lock);
 if(!g.enabled || !g.safe || !g.focused || !g.online || code<0 || code>255 || g.keys[code]==down)return;
 g.keys[code]=down;
 if(code==2 && down && g.anchored)g.aimGround();
 const char* name=code==1?"attack":code==2?"use":code==4?"pick":code=='E'?"inventory":
                   code=='Q'?"drop":code=='F'?"swap":code==27?"escape":nullptr;
 if(code=='E' && down)g.inventory=!g.inventory;
 if(code==27 && down)g.inventory=false;
 if(name)g.send({{"t","key"},{"k",name},{"down",down}});
 if(down && code>='1' && code<='9')g.send({{"t","slot"},{"n",code-'1'}});
}
void scroll(int delta){
 std::lock_guard guard(state.lock);
 if(delta && state.safe && state.focused)state.send({{"t","scroll"},{"d",delta}});
}
void controls(bool enabled,bool focused){
 auto& g=state;
 std::lock_guard guard(g.lock);
 if(enabled!=g.enabled){
   battle.stop();g.safe=false;g.inventory=false;g.enabled=enabled;g.anchored=false;g.forget();
 }
 g.focused=focused;
 if(!enabled || !g.online || !g.safe)return;
 auto edge=[&](int key,const char* action=nullptr){
   bool now=focused && (GetAsyncKeyState(key)&0x8000);
   bool changed=g.keys[key]!=now;
   g.keys[key]=now;
   if(action && changed)g.send({{"t","key"},{"k",action},{"down",now}});
   return now && changed;
 };
 if(!focused){
   if(g.keys[1]||g.keys[2]||g.keys[4]||g.keys['E']||g.keys['F']||g.keys['Q'])
     for(auto k:{"attack","use","pick","inventory","swap","drop"})g.send({{"t","key"},{"k",k},{"down",false}});
   std::fill_n(g.keys,256,false);g.mouse={};
 }
 if(edge(VK_F5))g.first=!g.first;
 if(edge(VK_F9)){
   bool grown=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;
   if(g.storm)g.send({{"t","storm"},{"op","summon"},{"dist",grown?170:70},{"up",grown?70:25},
                      {"phase",grown?4:0}});
   else fprintf(stderr,"JakCraft: Forge with Wither Storm required\n");
 }
}
std::vector<std::string> outgoing(){
 auto& g=state;
 std::lock_guard guard(g.lock);
 if(!g.columns.empty()){
   g.send({{"t","ground"},{"c",g.columns}});g.columns.clear();
 }
 std::vector<std::string> batch;
 batch.swap(g.events);
 return batch;
}
void incoming(const std::string& text){
 if(text.size()>1048576)return;
 const auto j=Json::parse(text,nullptr,false);
 if(!j.is_object())return;
 auto& g=state;
 const auto now=GetTickCount64();
 try{
   auto t=j.at("t").get<std::string>();
   if(t=="mcpos"){
     V p=j.at("pos").get<V>();
     float eye=j.at("eye");
     if(!valid(p)||!(eye>.05f && eye<3))return;
     std::lock_guard guard(g.lock);
     if(!g.safe || !g.walk || !g.anchored || j.at("session")!=g.generation ||
        distance(p,g.player)>96.f || p[1]<-63 || p[1]>320)return;
     g.gliding=j.value("fly",false);
     g.steve=p;g.eye=eye;g.poseTime=now;
   }else if(t=="pteleport"){
     auto p=j.at("pos").get<V>();
     std::lock_guard guard(g.lock);
     if(valid(p)&&g.enabled&&g.anchored&&!g.walk){g.teleport=p;g.pearl=now;}
   }else if(t=="mobs"){
     std::vector<Mob> next;
     for(const auto& row:j.at("m")){
       V p{row.at(2),row.at(3),row.at(4)};
       if(valid(p))next.push_back({row.at(0),p,row.size()>5?row.at(5).get<float>():20.f,
          row.size()>6?row.at(6).get<float>():20.f});
       if(next.size()==256)break;
     }
     std::lock_guard guard(g.lock);g.mobs.swap(next);g.mobsTime=now;
   }else if(t=="explosion"){
     auto p=j.at("pos").get<V>();float r=j.at("r");
     if(!valid(p)||!std::isfinite(r)||r<=0)return;
     std::lock_guard guard(g.lock);
     if(!g.enabled || !g.anchored)return;
     // A real explosion supersedes estimated rocket endpoints nearby.
     for(auto it=g.fireworks.begin();it!=g.fireworks.end();){
       auto& f=it->second.pos;
       if(fabsf(f[0]-p[0])+fabsf(f[1]-p[1])+fabsf(f[2]-p[2])<3)it=g.fireworks.erase(it);
       else ++it;
     }
     g.blast({p,std::clamp(r,1.f,12.f),now,j.value("src","").find("skull")!=std::string::npos});
   }else if(t=="proj"){
     for(const auto& row:j.at("p")){
       if(row.at(1)!="firework")continue;
       V p{row.at(2),row.at(3),row.at(4)};
       int id=row.at(0);
       std::lock_guard guard(g.lock);
       if(valid(p) && g.anchored && g.fireworks.size()<64)g.fireworks[id]={p,1.5f,now};
     }
   }
   else{
     std::lock_guard guard(g.lock);
     battle.receive(g,j,t,now);
   }
 }catch(const Json::exception&){return;}
}
int tick(int op,float* v,const float* aux){
 auto& g=state;
 std::lock_guard guard(g.lock);
 if(op==30)return g.enabled;
 if(op==23){
   g.safe=false;g.anchored=false;g.inventory=false;
   g.forget();battle.stop();g.reset();
   if(g.online && g.enabled){
     for(auto k:{"attack","use","pick","inventory","drop","swap"})g.send({{"t","key"},{"k",k},{"down",false}});
     if(g.storm){
       g.send({{"t","peds"},{"p",Json::array()}});
       g.send({{"t","vehs"},{"v",Json::array()}});
     }
   }
   return 0;
 }
 if(op==24)return g.enabled && g.safe && g.first;
 if(op==26)return !g.enabled || !g.safe?0:g.anchored?2:1;
 if(op==27)return g.safe && g.enabled?int(g.generation)+1:0;
 if(op==22){
   battle.stop();
   g.send({{"t","peds"},{"p",Json::array()}});
   g.send({{"t","vehs"},{"v",Json::array()}});
   return 0;
 }
 if(op==20)return battle.begin(g);
 if(op==21){battle.finish(g);return 0;}
 if(!g.enabled)return 0;
 if(op==0){
   if(!v || !valid({v[0],v[1],v[2]})){g.safe=false;return 0;}
   g.safe=true;
   if(g.online && g.anchored)g.schedule(g.player=g.mc(v));
   return 1;
 }
 if(!g.online || !g.anchored || !g.safe)return 0;
 if(op==31){
   bool wet=v[3]>0;
   auto now=GetTickCount64();
   if(wet!=battle.wet || (wet && now>=battle.water)){
     battle.wet=wet;battle.water=now+100;
     g.send({{"t","jakwater"},{"wet",wet},{"y",g.mc(v)[1]}});
   }
   return 0;
 }
 if(op==32){
   if(g.walk && g.poseTime && v[3]>0)g.send({{"t","jakhurt"},{"d",std::min(1000.f,v[3])}});
   return 0;
 }
 if(op==34)return g.gliding && !g.first && g.walk && GetTickCount64()-g.poseTime<1500;
 if(op==33)return g.walk && g.poseTime && GetTickCount64()-g.poseTime<1500;
 if(op>=40 && op<52){
   if(!battle.live || size_t(op-40)>=battle.marks.size())return 0;
   auto& m=battle.marks[op-40];
   for(int i=0;i<3;i++)v[i]=(m.pos[i]-g.offset[i])*unit;
   v[3]=m.hp;return m.id;
 }
 if(op==28){
   if(!g.walk || !g.poseTime || GetTickCount64()-g.poseTime>1500)return 0;
   for(int i=0;i<3;i++)v[i]=(g.steve[i]-g.offset[i])*unit;
   v[3]=g.eye*unit;return 1;
 }
 if(op==29){
   // The old mod ignores walk. Never enable its elytra drive mode.
   if(!g.walk && (g.heights.count(g.center) || battle.wet)){
     if(!g.groundTime)g.groundTime=GetTickCount64();
     if(GetTickCount64()-g.groundTime>=500)g.walk=true;
   }
   v[0]=float(g.generation);v[1]=g.walk?1.f:0.f;v[2]=g.first?1.f:0.f;
   int bits=0;
   if(g.focused&&!g.inventory){
     int i=0;
     for(int key: {int('W'),int('S'),int('A'),int('D'),VK_SPACE,VK_SHIFT,VK_CONTROL}){
       if(GetAsyncKeyState(key)&0x8000)bits|=1<<i;
       ++i;
     }
   }
   v[3]=float(bits);return 1;
 }
 if(op==9){std::copy_n(v,3,g.forward.begin());return 0;}
 if(op==1){
   if(g.pearl){
     auto age=GetTickCount64()-g.pearl;g.pearl=0;
     auto feet=g.mc(aux);
     if(age<500 && distance(feet,g.teleport)<64){
       for(int i=0;i<3;i++)v[i]=(g.teleport[i]-g.offset[i])*unit;
       v[1]+=unit;v[3]=1;return 2;
     }
   }
   // No op 2 since the previous cast means a miss or near-vertical normal.
   if(g.probing && g.retry<2)++g.retry;
   else{
     // Cool down an exhausted cell without caching it as solid. Otherwise
     // repeated misses at a cliff would starve the outer rings.
     if(g.probing)g.sampled[g.probe]=g.frame;
     g.probing=false;
     // Do not let a long item-use ray monopolize the cells under Steve.
     auto& queue=!g.urgent.empty()?g.urgent:g.corridor.empty()?g.todo:g.corridor;
     if(queue.empty())return 0;
     g.probe=queue.front();queue.pop_front();g.retry=0;
   }
   g.probeGeneration=g.generation;g.probing=true;
   float jitter=g.retry==1?.28f:g.retry==2?-.28f:0.f;
   v[0]=(g.probe.first+.5f+jitter-g.offset[0])*unit;
   // Retry above a ramp/ledge even after the player has started falling.
   v[1]=aux[1]+(g.retry==2?12.f:g.retry?5.f:1.2f)*unit;
   v[2]=(g.probe.second+.5f-jitter-g.offset[2])*unit;
   v[3]=1;
   return 1;
 }
 if(op==2 && g.probing && g.probeGeneration==g.generation){
   g.probing=false;
   float y=v[1]/unit+g.offset[1];
   if(y>=-63 && y<320 && g.columns.size()<4096){
     int top=int(floorf(y+.5f))-1;
     g.sampled[g.probe]=g.frame;
     auto old=g.heights.find(g.probe);
     if(old!=g.heights.end() && old->second==top &&
        (abs(g.probe.first-g.center.first)>1 || abs(g.probe.second-g.center.second)>1))return 0;
     g.heights[g.probe]=top;
     g.columns.insert(g.columns.end(),{g.probe.first,g.probe.second,std::max(-64,top-4),top});
   }
 }
 if(op==8){
   // Start along Jak's current heading. From here only relative mouse motion
   // affects the view. Consume the complete delta exactly once per game frame.
   constexpr float rad=0.01745329252f;
   if(!g.looking){
     if(!valid({aux[0],aux[1],aux[2]}))return 0;
     g.yaw=atan2f(-aux[0],aux[2])/rad;
     g.pitch=0.f;
     g.looking=true;
   }
   if(g.focused && !g.inventory){
     g.yaw=std::remainder(g.yaw+g.mouse[0]*.15f,360.f);
     g.pitch=std::clamp(g.pitch+g.mouse[1]*.15f,-89.9f,89.9f);
   }
   g.mouse={};
   float y=g.yaw*rad,p=g.pitch*rad;
   v[0]=-sinf(y)*cosf(p);v[1]=-sinf(p);v[2]=cosf(y)*cosf(p);v[3]=0.f;
   return 1;
 }
 if(op==3){
   auto now=GetTickCount64();
   for(auto it=g.fireworks.begin();it!=g.fireworks.end();){
     if(now-it->second.time<250){++it;continue;}
     if(now-it->second.time<800)g.blast(it->second);
     it=g.fireworks.erase(it);
   }
   while(!g.explosions.empty()){
     auto e=g.explosions.front();g.explosions.pop_front();
     if(now-e.time>1000)continue;
     for(int i=0;i<3;i++)v[i]=(e.pos[i]-g.offset[i])*unit;
     v[3]=e.size*unit;return e.skull?2:1;
   }
 }
 if(op>=4 && op<=6)g.melee(op,v,aux);
 if(op>=10 && op<=13)g.shoot(op,v,aux);
 return 0;
}
}
