#include "ipc.h"
#include <cassert>
using namespace jakcraft;
int main(){
  auto h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,298602496,nullptr);
  assert(h);
  auto p=static_cast<unsigned char*>(MapViewOfFile(h,FILE_MAP_ALL_ACCESS,0,0,298602496));
  assert(p);
  Mapping map; map.base=p;
  Image frame;
  auto put=[&](int offset,auto value){memcpy(p+offset,&value,sizeof value);};
  put(0,0x5450434d);put(4,1);put(8,4096);put(12,3);put(16,int64_t(99532800));
  put(24,3840);put(28,2160);put(44,77);
  for(int i=0;i<3;i++){
    Slot s{};s.w=2;s.h=1;s.nearZ=.05f;s.farZ=300;s.fov=70;s.flags=i==0?2:i+5;
    s.seq=1;s.host=9+i;
    put(32,int64_t(i+1));put(40,i);put(256+i*128,s);
    assert(!map.copy(77,frame));
    s.seq=2;put(256+i*128,s);
    memset(p+4096+i*99532800,11+i,24);
    assert(!map.copy(78,frame));
    assert(map.copy(77,frame) && frame.s.host==9+i && frame.bytes.size()==24 && frame.bytes[23]==11+i);
    assert(!map.copy(77,frame));
  }
  CloseHandle(h);
  WSADATA wsa{};assert(!WSAStartup(MAKEWORD(2,2),&wsa));
  Socket listener,client,peer;
  listener.fd=socket(AF_INET,SOCK_STREAM,0);
  sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
  assert(!bind(listener.fd,reinterpret_cast<sockaddr*>(&addr),sizeof addr));
  assert(!listen(listener.fd,1));
  int len=sizeof addr;
  assert(!getsockname(listener.fd,reinterpret_cast<sockaddr*>(&addr),&len));
  client.fd=socket(AF_INET,SOCK_STREAM,0);
  puts("PASS: 3 slots, flags 2/6/7, odd sequence, PID, duplicate");
  if(connect(client.fd,reinterpret_cast<sockaddr*>(&addr),len)){
    fprintf(stderr,"Loopback failed: WSA %d\n",WSAGetLastError());
    return 2;
  }
  peer.fd=accept(listener.fd,nullptr,nullptr);
  for(auto extra:{"",",\"mc\":\"1.20.1\",\"storm\":true"}){
    std::string hello=R"({"t":"hello","v":1,"shm":"Local\\MCPassthroughFrame","pid":77)";
    hello+=extra;hello+="}";
    auto data=std::string(1,char(129))+char(hello.size())+hello;
    assert(peer.transfer(data.data(),int(data.size()),true));
    int pid=0;assert(client.receive(pid) && pid==77);
    std::string msg=R"({"t":"cam","p":[0,64,0],"r":[0,0]})";
    assert(client.sendText(msg));
    char buf[256];assert(peer.transfer(buf,int(msg.size()+6)));
    assert((buf[1]&128) && (buf[1]&127)==msg.size());
    for(size_t i=0;i<msg.size();i++)assert(char(buf[i+6]^buf[2+i%4])==msg[i]);
  }
  puts("PASS: 3 slots, flags 2/6/7, odd sequence, PID, duplicate, hello and masked frame");
}
