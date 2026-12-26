// Shared world state. All calls hold Game::lock. No GOAL pointers survive a call.
float distance(V a,V b){
 float s=0;
 for(int i=0;i<3;i++){float d=a[i]-b[i];s+=d*d;}
 return sqrtf(s);
}
struct Proxy {
 int h=0,kind=0,slot=-1,targetId=-1;
 std::string type;
 V point{},grab{},velocity{};
 ULONGLONG seen=0,held=0,panic=0,contact=0,shot=0;
 float pending=0,maxVehicleHP=20;
 bool eaten=false;
};
struct Battle {
 std::map<int,Proxy> actors;
 std::vector<Mob> storms,marks;
 std::set<std::array<int,3>> blocks;
 ULONGLONG received=0,frame=0,publish=0,water=0;
 int serial=10000;
 bool live=false,sending=false,wet=false,synced=false;
 Json people,vehicles,meta;
 void stop(){
   actors.clear();storms.clear();marks.clear();blocks.clear();received=publish=water=0;
   live=sending=wet=synced=false;people=vehicles=meta=Json::array();
 }
 Proxy* find(int h){
   for(auto& [pid,a]:actors)if(a.h==h)return &a;
   return nullptr;
 }
 void receive(Game& g,const Json& j,const std::string& t,ULONGLONG now){
   if(!g.safe || !g.enabled || !g.anchored || !g.online)return;
   if(t=="blocks"){
     for(auto k:{"clear","set"}){
       if(!j.contains(k))continue;
       auto& row=j.at(k);
       for(size_t i=0;i+2<row.size() && i<196608;i+=3){
         std::array<int,3> b{row.at(i),row.at(i+1),row.at(i+2)};
         if(k[0]=='c')blocks.erase(b);
         else if(blocks.size()<65536)blocks.insert(b);
       }
     }
   }else if(t=="storms"){
     std::vector<Mob> next;
     for(auto& r:j.at("s")){
       V p{r.at(2),r.at(3),r.at(4)};
       p[1]+=std::clamp(r.at(6).get<float>()*.4f,1.f,32.f);
       if(valid(p))next.push_back({r.at(0),p});
       if(next.size()==12)break;
     }
     received=now;storms.swap(next);
   }else if(t=="grab"){
     for(auto& [id,a]:actors)a.held=0;
     for(auto& r:j.at("g")){
       auto a=find(r.at(0));
       if(!a || r.at(1)!=(a->kind==1?1:0))continue;
       V p{r.at(2),r.at(3),r.at(4)},v{r.at(5),r.at(6),r.at(7)};
       if(valid(p)&&valid(v)&&distance(p,a->point)<128){
         a->grab=p;a->velocity=v;a->held=now;
       }
     }
   }else if(t=="eaten"){
     if(auto a=find(j.at("h"));a && j.at("k")==int(a->kind==1))a->eaten=true;
   }else if(t=="mobhit"){
     float d=j.at("d");
     if(auto a=find(j.at("h")); a && d>0 && d<=1000)a->pending=std::min(1000.f,a->pending+d);
   }else if(t=="rip"){
     V p=j.at("pos").get<V>();
     if(valid(p)&&distance(g.player,p)<48)g.blast({p,1.5f,now});
   }
 }
 bool begin(Game& g){
   frame=GetTickCount64();
   live=g.safe && g.enabled && g.online && g.anchored;
   marks.clear();
   if(!live)return false;
   if(frame-received<2000)marks=storms;
   // Preserve identity as the client sorts nearby mobs by distance.
   for(auto& mark:marks)for(auto& m:g.mobs)if(m.id==mark.id){mark.hp=m.hp;mark.maxHp=m.maxHp;break;}
   if(frame-g.mobsTime<1200)for(auto m:g.mobs){
     if(marks.size()>=12)break;
     if(std::none_of(marks.begin(),marks.end(),[&](const Mob& other){return other.id==m.id;})){
       m.pos[1]+=.8f;marks.push_back(m);
     }
   }
   sending=frame>=publish;
   if(sending){people=vehicles=meta=Json::array();publish=frame+70;}
   if(!synced){g.send({{"t","blocksync"},{"r",20}});synced=true;}
   return true;
 }
 // Resolve the shortest horizontal displacement, or land on a top face.
 // Sweep in quarter-block steps for fast traffic, with a hard work limit.
 bool collide(V from,V& p,bool car){
   if(blocks.empty())return false;
   float r=car?1.15f:.31f;
   float len=distance(from,p);
   if(len>(car?32.f:8.f))from=p;
   int steps=std::clamp(int(ceilf(distance(from,p)*4)),1,car?64:32);
   for(int i=1;i<=steps;i++){
     V q;for(int k=0;k<3;k++)q[k]=from[k]+(p[k]-from[k])*i/steps;
     for(int x=int(floorf(q[0]-r));x<=int(floorf(q[0]+r));x++)
     for(int z=int(floorf(q[2]-r));z<=int(floorf(q[2]+r));z++)
     for(int y=int(floorf(q[1]+(car?-.65f:.01f)));y<=int(floorf(q[1]+(car?.95f:1.59f)));y++){
       if(!blocks.count({x,y,z}))continue;
       // A hovercar origin is near its center, not the soles of a pedestrian.
       // Resolve against the entering face even on long walls and at corners.
       if(car && from[0]+r<=x)q[0]=x-r-.001f;
       else if(car && from[0]-r>=x+1)q[0]=x+1+r+.001f;
       else if(car && from[2]+r<=z)q[2]=z-r-.001f;
       else if(car && from[2]-r>=z+1)q[2]=z+1+r+.001f;
       else if(car && from[1]-.65f>=y+1)q[1]=y+1.651f;
       else if(!car && (from[1]>=y+.98f || q[1]>y+.75f))q[1]=float(y+1);
       else if(fabsf(q[0]-x-.5f)>fabsf(q[2]-z-.5f))q[0]=q[0]<x+.5f?x-r-.001f:x+1+r+.001f;
       else q[2]=q[2]<z+.5f?z-r-.001f:z+1+r+.001f;
       p=q;return true;
     }
   }
   return false;
 }
 int update(Game& g,int pid,int flags,const float* point,float* out){
   int kind=flags&7;
   if(!live || !kind || !pid)return 0;
   V p=g.mc(point);
   if(!valid(p) || (!actors.count(pid) && actors.size()>=128))return 0;
   Proxy& a=actors[pid];
   if(a.kind!=kind){a=Proxy{};a.h=++serial;a.kind=kind;a.point=p;}
   a.seen=frame;
   if(a.eaten){actors.erase(pid);return 4;}
   bool carried=a.held && frame>=a.held && frame-a.held<400;
   auto write=[&](V x){
     for(int i=0;i<3;i++)out[i]=(x[i]-g.offset[i])*unit;
     out[3]=1;
   };
   bool blocked=!carried && collide(a.point,p,kind==1);
   a.point=p;
   if(sending){
     auto& rows=kind==1?vehicles:people;
     rows.push_back({a.h,p[0],p[1],p[2]});
   }
   a.slot=-1;
   if(carried){
     V q=a.grab;
     for(int i=0;i<3;i++)q[i]+=std::clamp(a.velocity[i],-80.f,80.f)*std::min(.05f,(frame-a.held)*.001f);
     write(q);return 8;
   }
   if(blocked){write(p);return 128;}
   if(marks.empty() || kind==1)return 0;
   // A stable draw per actor and session. Give the storm priority, while
   // keeping a share of the defenders on other live threats.
   unsigned seed=unsigned(pid)*2654435761u+g.generation*2246822519u;
   a.slot=!storms.empty() && frame-received<2000 && (seed&1)?0:int((seed>>3)%marks.size());
   if(!(!storms.empty() && frame-received<2000 && (seed&1)))
     for(size_t i=0;i<marks.size();++i)if(marks[i].id==a.targetId){a.slot=int(i);break;}
   auto& target=marks[a.slot];a.targetId=target.id;
   if(kind==3 && frame>=a.panic){
     a.panic=frame+1100;write(target.pos);out[3]=std::max(96.f,distance(p,target.pos)+8)*unit;return 16;
   }
   if(kind==2){write(target.pos);out[3]=float(a.slot);return 32;}
   return 0;
 }
 int event(Game& g,int pid,int op,const float* pt,float* v){
   auto it=actors.find(pid);
   if(!live || it==actors.end())return 0;
   auto& a=it->second;
   if(op==70 && a.kind==1 && v && pt && !a.eaten && !a.held){
     V p=g.mc(pt);
     if(!valid(p) || !collide(a.point,p,true))return 0;
     a.point=p;
     for(int k=0;k<3;k++)v[k]=(p[k]-g.offset[k])*unit;
     v[3]=1;return 1;
   }
   if(op==69 && a.kind==1){
     // Vehicle HP is normalized in Jak. v.w is in physical damage units.
     a.maxVehicleHP=v[3];
     v[3]=a.pending;a.pending=0;return 1;
   }
   if(op==65){float d=a.pending;a.pending=0;v[3]=d;return d>0;}
   if(a.kind!=2 || a.slot<0 || a.slot>=int(marks.size()))return 0;
   if(op==64)return 1;
   auto& target=marks[a.slot];
   if(op==68){
     if(!a.shot || frame-a.shot>20000)return 0;
     for(int k=0;k<3;k++)v[k]=(target.pos[k]-g.offset[k])*unit;
     v[3]=1;return 1;
   }
   if(op==66){
     a.shot=frame;
     V start=g.mc(pt);
     float speed=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
     float d=distance(start,target.pos);
     if(!valid(start) || !(speed>1 && speed<1280*unit) || d<.01f)return 0;
     for(int k=0;k<3;k++)v[k]=(target.pos[k]-start[k])*(speed/d);
     g.send({{"t","jakshot"},{"h",a.h},{"id",target.id},{"pos",start},
             {"speed",speed/(20*unit)},{"d",v[3]>0 && v[3]<=1000?v[3]:1.f}});
     return 1;
   }
   if(op!=67 || !v)return 0;
   // Gun users must never deal a synthetic melee hit in addition to a shot.
   if(a.type.find("guard")!=std::string::npos || a.type=="wlander_male" ||
      a.type.find("marauder")!=std::string::npos || (a.shot && frame-a.shot<3000))return 0;
   if(distance(a.point,target.pos)>=3.25f)return 1;
   if(frame>=a.contact && v[3]>0 && v[3]<=1000 && distance(a.point,target.pos)<3.25f){
     a.contact=frame+850;
     g.send({{"t","jakmelee"},{"h",a.h},{"id",target.id},{"d",v[3]}});return 0;
   }
   return 0;
 }
 void finish(Game& g){
   for(auto it=actors.begin();it!=actors.end();){
     if(frame-it->second.seen>1200)it=actors.erase(it);else ++it;
   }
   if(!live || !sending)return;
   g.send({{"t","jakmeta"},{"actors",meta}});
   g.send({{"t","peds"},{"p",people}});
   g.send({{"t","vehs"},{"v",vehicles}});
 }
};
Battle battle;
