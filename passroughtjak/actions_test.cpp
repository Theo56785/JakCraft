#include "actions.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <thread>
#include <chrono>
using namespace jakcraft;
int main(){
 float feet[]={6144,12288,18432,1}, offset[]={-1,62,-3}, v[4]{},fwd[]={0,0,1,0};
 assert(!tick(0,feet,v));
 assert(!tick(30,nullptr,nullptr) && !tick(26,nullptr,nullptr));
 controls(true,false);
 assert(tick(30,nullptr,nullptr) && !tick(26,nullptr,nullptr));
 assert(!tick(0,nullptr,nullptr) && !tick(26,nullptr,nullptr));
 connected(true);
 origin(offset);
 assert(tick(0,feet,v));
 assert(tick(26,nullptr,nullptr)==2);
 assert(outgoing().back()==R"({"t":"clear"})");
 assert(tick(1,v,feet) && v[0]==9216 && fabsf(v[1]-19660.8f)<1 && v[2]==21504);
 v[1]=12288;
 tick(2,v,feet);
 assert(outgoing().at(0)==R"({"c":[0,0,59,63],"t":"ground"})");
 int n=1;
 while(tick(1,v,feet))++n;
 assert(n==7201); // 2400 misses with two offset retries each
 for(int i=0;i<30;i++)tick(0,feet,v);
 assert(tick(1,v,feet));
 v[1]=12288;tick(2,v,feet);
 incoming(R"({"t":"pteleport","pos":[1,64,2]})");
 assert(tick(1,v,feet)==2 && v[0]==2*unit && v[1]==3*unit);
 controls(true,true);
 tick(9,fwd,feet);
 assert(tick(8,v,fwd) && v[2]>.99999f);
 motion(300,-100);motion(300,-100);
 assert(tick(8,v,fwd) && fabsf(v[0]+.8660254f)<.0001f && fabsf(v[1]-.5f)<.0001f);
 assert(tick(8,v,fwd) && fabsf(v[1]-.5f)<.0001f); // no recenter
 motion(2400,10000);
 assert(tick(8,v,fwd) && v[1]<-.9999f && v[0]<0);
 motion(-600,-20000);
 assert(tick(8,v,fwd) && v[1]>.9999f && v[2]>0);
 motion(0,89.9f/.15f);
 assert(tick(8,v,fwd) && v[2]>.99999f);
 button('E',true);motion(600,50);button('E',false);
 assert(tick(8,v,fwd) && v[2]>.99999f);
 button(27,true);button(27,false);
 outgoing();
 button(1,true);button(1,true);button(1,false);button(2,true);button('9',true);scroll(1);
 controls(true,false);
 assert(tick(30,nullptr,nullptr) && tick(26,nullptr,nullptr)==2);
 // Finish the eight immediate neighbors before probing the right-click ray.
 for(int i=0;i<8;i++){
   assert(tick(1,v,feet)==1);
   assert(fabsf(v[0]/unit+offset[0]-.5f)<=1 && fabsf(v[2]/unit+offset[2]-.5f)<=1);
   v[1]=feet[1];tick(2,v,feet);
 }
 assert(tick(1,v,feet)==1 && v[2]==4.5f*unit);
 auto keys=outgoing();
 assert(keys.size()==12 && keys.back().find("ground")!=std::string::npos && keys[3].find("\"n\":8")!=std::string::npos);
 incoming(R"({"t":"explosion","pos":[1,65,2],"r":4,"src":"tnt"})");
 assert(tick(3,v,feet) && v[0]==12288 && v[1]==18432 && v[2]==30720 && v[3]==24576);
 assert(!tick(3,v,feet));
 incoming(R"({"t":"mobs","m":[[10,"zombie",0,64,1],[20,"zombie",0,64,-1]]})");
 tick(4,feet,fwd);assert(outgoing().size()==2);
 tick(5,feet,fwd);assert(outgoing().size()==1);
 tick(6,feet,fwd);assert(outgoing().size()==2);
 for(int op=10;op<=13;op++){
   tick(op,feet,fwd);
   auto batch=outgoing();
   assert(batch.size()==(op==10?5u:1u));
   assert(batch[0].find(op==13?"minecraft:fireball":"minecraft:arrow")!=std::string::npos);
 }
 incoming(R"({"t":"proj","p":[[88,"firework",1,65,1]]})");
 incoming(R"({"t":"explosion","pos":[1,65,1],"r":2})");
 assert(tick(3,v,feet) && !tick(3,v,feet));
 incoming(R"({"t":"storms","s":[[80,4,20,90,8,8,12,22]],"b":[]})");
 assert(tick(20,v,v));
 assert(tick(40,v,v)==80 && v[1]>0);
 assert(actor(10,2,feet,v)==32);
 v[3]=5;describe(10,"crimson-guard",v);
 assert(actor(11,3,feet,v)==16);
 assert(actor(12,1,feet,v)==0);
 tick(21,v,v);
 auto batch=outgoing();
 assert(batch.size()==4 && batch[0].find("blocksync")!=std::string::npos &&
        batch[1].find("guard_krimzon")!=std::string::npos &&
        batch[2].find("10001")!=std::string::npos && batch[3].find("10003")!=std::string::npos);
 assert(tick(20,v,v) && actor(10,2,feet,v)==32 && actor(10,64,v,v));
 assert(outgoing().empty()); // no fake arrows, even for guards with live targets
 float speed[4]={819200,0,0,5};
 assert(actor(10,66,feet,speed));
 assert(fabsf(sqrtf(speed[0]*speed[0]+speed[1]*speed[1]+speed[2]*speed[2])-819200)<1);
 assert(actor(10,68,feet,v) && v[1]>0);
 auto shots=outgoing();
 assert(shots.size()==1 && shots[0].find("jakshot")!=std::string::npos &&
        shots[0].find("\"d\":5")!=std::string::npos);
 incoming(R"({"t":"mobhit","h":10001,"d":5})");
 assert(actor(10,65,v,v) && v[3]==5 && !actor(10,65,v,v));
 incoming(R"({"t":"mobhit","h":10003,"d":4})");
 v[3]=18;assert(actor(12,69,v,v) && v[3]==4);
 v[3]=14;assert(actor(12,69,v,v) && v[3]==0);
 // A civilian car must stop on the entry side of a continuous wall,
 // including when its origin is above the block and one frame spans it.
 float car[]={-3*unit,2.9f*unit,3*unit,1},end[]={5*unit,2.9f*unit,3*unit,1};
 assert(actor(13,1,car,v)==0);
 incoming(R"({"t":"blocks","set":[0,64,-1,0,64,0,0,64,1],"clear":[]})");
 assert(actor(13,70,end,v) && v[0]<0 && fabsf(v[1]-car[1])<1);
 assert(actor(13,70,end,v) && v[0]<0);
 incoming(R"({"t":"blocks","set":[],"clear":[0,64,-1,0,64,0,0,64,1]})");
 assert(!actor(13,70,end,v));
 incoming(R"({"t":"blocks","set":[0,64,0],"clear":[]})");
 assert(actor(12,1,feet,v)==128);
 incoming(R"({"t":"blocks","set":[],"clear":[0,64,0]})");
 assert(actor(12,1,feet,v)==0);
 incoming(R"({"t":"explosion","src":"flaming_wither_skull","pos":[0,64,1],"r":2})");
 assert(tick(3,v,feet)==2);
 incoming(R"({"t":"grab","g":[[10003,1,2,68,3,0,0,0]]})");
 assert(tick(20,v,v));
 assert(actor(12,1,feet,v)==8 && v[1]==6*unit);
 incoming(R"({"t":"eaten","h":10003,"k":0})");
 assert(actor(12,9,feet,v)==8);
 incoming(R"({"t":"eaten","h":10003,"k":1})");
 assert(actor(12,9,feet,v)==4);
 incoming(R"({"t":"storms","s":[],"b":[]})");
 incoming(R"({"t":"mobs","m":[[91,"zombie",0,64,1,15,20]]})");
 assert(tick(20,v,v) && tick(40,v,v)==91 && v[3]==15);
 assert(actor(14,2,feet,v)==32);
 v[3]=3;describe(14,"metalhead",v);
 outgoing();
 assert(!actor(14,67,feet,v));
 auto hit=outgoing();
 assert(hit.size()==1 && hit[0].find("jakmelee")!=std::string::npos &&
        hit[0].find("\"h\":10005")!=std::string::npos && hit[0].find("\"id\":91")!=std::string::npos);
 assert(!actor(14,67,feet,v) && outgoing().empty());
 assert(actor(10,2,feet,v)==32);
 incoming(R"({"t":"mobs","m":[]})");
 assert(tick(20,v,v) && !actor(10,2,feet,v));
 tick(21,v,v);outgoing();
 incoming(R"({"t":"storms","s":[[81,2,20,90,8,8,12,22]]})");
 assert(tick(20,v,v) && actor(10,2,feet,v)==32);
 assert(tick(24,v,v));
 assert(tick(29,v,feet) && v[1]==0);
 int session=int(v[0]);
 std::this_thread::sleep_for(std::chrono::milliseconds(510));
 assert(tick(29,v,feet) && v[1]==1 && v[2]==1);
 auto pose=[](int id){
   return std::string("{\"t\":\"mcpos\",\"session\":")+std::to_string(id)+
          ",\"pos\":[1,65,2],\"eye\":1.27}";
 };
 incoming(pose(session-1));assert(!tick(28,v,feet));
 incoming(pose(session));
 assert(tick(28,v,feet) && v[0]==2*unit && v[1]==3*unit && v[2]==5*unit &&
        fabsf(v[3]-1.27f*unit)<1);
 assert(tick(33,v,v));
 v[3]=1;tick(31,v,v);tick(32,v,v);
 auto water=outgoing();
 assert(water.size()==2 && water[0].find("jakwater")!=std::string::npos &&
         water[1].find("jakhurt")!=std::string::npos);
 tick(22,v,v);outgoing();
 assert(tick(28,v,feet) && tick(33,v,v) && !actor(10,64,v,v));
 controls(true,true);
 button('E',true);button('E',false);button(27,true);
 auto controlsBatch=outgoing();
 assert(controlsBatch.size()>=3);

 tick(23,v,v);
 assert(tick(30,nullptr,nullptr) && !tick(26,nullptr,nullptr));
 incoming(pose(session));
 assert(!tick(20,v,v) && !actor(10,64,v,v) && !tick(1,v,feet));
 assert(!tick(28,v,v) && !tick(26,v,v) && !tick(8,v,fwd));
 for(auto& s:outgoing())assert(s.find("10001")==std::string::npos);
 disconnected();
 assert(!tick(20,v,v));
 tick(21,v,v);
 assert(tick(0,feet,v)&&!tick(1,v,feet));
 controls(false,false);assert(!tick(0,feet,v));
 assert(!tick(30,nullptr,nullptr) && !tick(26,nullptr,nullptr));
 puts("PASS actor metadata, contact, authentic shots, collision, water, HP, streaming, mouse yaw/pitch limits, inventory, Steve position/eye height, stale session, transition reset, Storm proxies/grabs/release, mouse, hotbar, teleport, terrain, coordinates, explosion, melee, Morph Gun, disconnect, visibility switch");
}