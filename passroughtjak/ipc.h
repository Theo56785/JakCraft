#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#ifdef JAKCRAFT
#include "actions.h"
#endif
#include <chrono>

namespace jakcraft {
struct Slot {
  int64_t seq,frame,host;
  int w,h;
  float nearZ,farZ,fov;
  int flags;
  double eye[3];
  float yaw,pitch,roll;
  int fp;
  int64_t capture,publish;
};
static_assert(sizeof(Slot)==104 && offsetof(Slot,eye)==48 && offsetof(Slot,capture)==88);
struct Image {
  Slot s{};
  std::vector<unsigned char> bytes;
  uint64_t received=0;
};
struct Mapping {
  const unsigned char* base=nullptr;
  int64_t last=0;
  ~Mapping(){if(base) UnmapViewOfFile(base);}
  template<class T> T read(size_t off) const {
    return *reinterpret_cast<const volatile T*>(base+off);
  }
  bool copy(int pid,Image& out) {
    if(!base) {
      HANDLE h=OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\MCPassthroughFrame");
      if(!h)return false;
      base=static_cast<const unsigned char*>(MapViewOfFile(h,FILE_MAP_READ,0,0,298602496));
      CloseHandle(h);
      if(!base)return false;
    }
    if(read<int>(0)!=0x5450434d || read<int>(4)!=1 || read<int>(8)!=4096 ||
       read<int>(12)!=3 || read<int64_t>(16)!=99532800 || read<int>(24)!=3840 ||
       read<int>(28)!=2160 || read<int>(44)!=pid)return false;
    auto pub=read<int64_t>(32);
    int i=read<int>(40);
    if(!pub || pub==last || i<0 || i>2)return false;
    size_t d=256+128*i;
    auto seq=read<int64_t>(d);
    if(!seq || (seq&1))return false;
    MemoryBarrier();
    auto& s=out.s;
    memcpy(&s,base+d,sizeof s);
    if(s.seq!=seq || s.w<1 || s.w>3840 || s.h<1 || s.h>2160 ||
       !(s.nearZ>0 && s.farZ>s.nearZ && s.farZ<1e8 && s.fov>1 && s.fov<179) ||
       !std::isfinite(s.yaw+s.pitch+s.roll) || (s.flags!=2 && s.flags!=6 && s.flags!=7))return false;
    for(double v:s.eye)if(!std::isfinite(v))return false;
    size_t n=size_t(s.w)*s.h*12;
    out.bytes.resize(n);
    memcpy(out.bytes.data(),base+4096+99532800*i,n);
    MemoryBarrier();
    if(read<int64_t>(d)!=seq)return false;
    last=pub;
    out.received=GetTickCount64();
    return true;
  }
};

inline std::string b64(const unsigned char* data,DWORD size){
  char buf[64]; DWORD count=sizeof buf;
  if(!CryptBinaryToStringA(data,size,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,buf,&count))return {};
  return buf;
}
struct Socket {
  SOCKET fd=INVALID_SOCKET;
  ~Socket(){if(fd!=INVALID_SOCKET)closesocket(fd);}
  bool transfer(char* p,int n,bool write=false){
    while(n>0){
      int k=write ? send(fd,p,n,0) : recv(fd,p,n,0);
      if(k<=0)return false;
      n-=k;p+=k;
    }
    return true;
  }
  bool open(){
    fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(fd==INVALID_SOCKET)return false;
    sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(25599);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    DWORD timeout=500;
    for(int opt:{SO_RCVTIMEO,SO_SNDTIMEO})
      setsockopt(fd,SOL_SOCKET,opt,reinterpret_cast<char*>(&timeout),sizeof timeout);
    if(connect(fd,reinterpret_cast<sockaddr*>(&a),sizeof a))return false;
    BOOL yes=TRUE;
    setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<char*>(&yes),sizeof yes);
    unsigned char nonce[16],digest[20];
    if(BCryptGenRandom(nullptr,nonce,sizeof nonce,BCRYPT_USE_SYSTEM_PREFERRED_RNG))return false;
    auto key=b64(nonce,16);
    auto seed=key+"258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    BCRYPT_ALG_HANDLE alg{};
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA1_ALGORITHM,nullptr,0))return false;
    auto status=BCryptHash(alg,nullptr,0,reinterpret_cast<PUCHAR>(seed.data()),ULONG(seed.size()),digest,20);
    BCryptCloseAlgorithmProvider(alg,0);
    if(status)return false;
    std::string req="GET / HTTP/1.1\r\nHost: 127.0.0.1:25599\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: "+key+"\r\nSec-WebSocket-Version: 13\r\n\r\n";
    if(!transfer(req.data(),int(req.size()),true))return false;
    std::string response;
    char c;
    while(response.size()<8192 && transfer(&c,1)){
      response+=c;
      if(response.ends_with("\r\n\r\n"))
        return response.starts_with("HTTP/1.1 101") && response.find(b64(digest,20))!=std::string::npos;
    }
    return false;
  }
  bool sendText(const std::string& data,int opcode=1){
    if(data.size()>65535)return false;
    std::string buf(1,char(128|opcode));
    if(data.size()<126)buf+=char(128|data.size());
    else {buf+=char(254);buf+=char(data.size()>>8);buf+=char(data.size());}
    unsigned char mask[4];
    if(BCryptGenRandom(nullptr,mask,4,BCRYPT_USE_SYSTEM_PREFERRED_RNG))return false;
    buf.append(reinterpret_cast<char*>(mask),4);
    for(size_t i=0;i<data.size();i++)buf+=char(data[i]^mask[i%4]);
    return transfer(buf.data(),int(buf.size()),true);
  }
  std::string partial;
  bool receive(int& pid){
    unsigned char h[2];
    if(!transfer(reinterpret_cast<char*>(h),2) || (h[1]&128))return false;
    int op=h[0]&15;
    uint64_t n=h[1];
    int ext=n==126?2:n==127?8:0;
    if(ext)n=0;
    while(ext--){ unsigned char b;if(!transfer(reinterpret_cast<char*>(&b),1))return false;n=n*256+b;}
    if(n>33554432 || op==8 || (op>=8 && n>125))return false;
    std::string data(size_t(n),'\0');
    if(!transfer(data.data(),int(n)))return false;
    if(op==9)return sendText(data,10);
    if(op==0 || op==1){
      if(op==1)partial.clear();
      if(partial.size()+data.size()>33554432)return false;
      partial+=data;
      if(!(h[0]&128))return true;
      data.swap(partial);partial.clear();
      op=1;
    }
    if(!pid && op==1){
      auto pos=data.find("\"pid\":");
      if(!data.starts_with("{\"t\":\"hello\",\"v\":1,\"shm\":\"Local\\\\MCPassthroughFrame\",") ||
         pos==std::string::npos)return false;
      pid=atoi(data.c_str()+pos+6);
      if(pid<=0)return false;
      fprintf(stderr,"JakCraft connected: %s\n",data.c_str());
#ifdef JAKCRAFT
      connected(data.find("\"storm\":true")!=std::string::npos);
#endif
    }
#ifdef JAKCRAFT
    else if(pid && op==1)incoming(data);
#endif
    return true;
  }
};

class Link {
  std::atomic<bool> end{false};
  std::atomic<unsigned> epoch{0};
  std::mutex lock;
  std::string pending;
  Image ready;
  void run(){
    WSADATA wsa{};
    if(WSAStartup(MAKEWORD(2,2),&wsa))return;
    Image scratch;
    while(!end){
      unsigned session=epoch;
      if(!(session&1)){Sleep(20);continue;}
      Socket ws;
      if(ws.open()){
        Mapping mapping;
        int pid=0;
        auto start=GetTickCount64();
        while(!end && epoch==session){
          fd_set fds;FD_ZERO(&fds);FD_SET(ws.fd,&fds);
          timeval tv{0,2000};
          int count=select(0,&fds,nullptr,nullptr,&tv);
          if(count<0 || (count && !ws.receive(pid)))break;
          if(!pid){if(GetTickCount64()-start>3000)break;continue;}
          std::string msg;
          {std::lock_guard guard(lock);msg.swap(pending);}
          if(!msg.empty() && !ws.sendText(msg))break;
#ifdef JAKCRAFT
          bool ok=true;
          auto stamp=tick(27,nullptr,nullptr);
          for(const auto& event:outgoing()){
            if(stamp!=tick(27,nullptr,nullptr))break;
            if(!ws.sendText(event)){ok=false;break;}
          }
          if(!ok)break;
#endif
          if(mapping.copy(pid,scratch)){
            std::lock_guard guard(lock);
            if(session==epoch)std::swap(scratch,ready);
          }
        }
#ifdef JAKCRAFT
        if(pid && epoch!=session){
          ws.sendText(R"({"t":"key","k":"attack","down":false})");
          ws.sendText(R"({"t":"key","k":"use","down":false})");
          for(auto k:{"inventory","pick","swap","drop"})
            ws.sendText(std::string("{\"t\":\"key\",\"k\":\"")+k+"\",\"down\":false}");
          ws.sendText(R"({"t":"peds","p":[]})");
          ws.sendText(R"({"t":"vehs","v":[]})");
          ws.sendText(R"({"t":"clear"})");
        }
        disconnected();
#endif
      }
      {std::lock_guard guard(lock);ready.received=0;}
      for(int i=0;i<25 && !end && epoch==session;i++)Sleep(20);
    }
    WSACleanup();
  }
  std::thread worker;
 public:
  Link():worker([this]{run();}){}
  ~Link(){end=true;worker.join();}
  void toggle(){std::lock_guard guard(lock);++epoch;pending.clear();ready.received=0;}
  bool exchange(std::string msg,Image& dst){
    std::lock_guard guard(lock);
    pending=std::move(msg);
    if(!ready.received)return false;
    std::swap(dst,ready);ready.received=0;return true;
  }
};
}
