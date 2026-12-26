// MSVC STL entry points used by the existing Release objects.
// Keep the original ABI, without importing vector_algorithms.obj.
#define _USE_STD_VECTOR_ALGORITHMS 0
#include <algorithm>
#include <cstdint>
#include <cstring>
template<class T>
static const void* find_value(const void* a,const void* b,T x) noexcept {
  auto p=static_cast<const unsigned char*>(a);
  while(p!=b){
    T current;
    memcpy(&current,p,sizeof(T));
    if(current==x)return p;
    p+=sizeof(T);
  }
  return b;
}
extern "C" {
const void* __stdcall __std_find_trivial_1(const void* a,const void* b,uint8_t x) noexcept{return find_value(a,b,x);}
const void* __stdcall __std_find_trivial_2(const void* a,const void* b,uint16_t x) noexcept{return find_value(a,b,x);}
const void* __stdcall __std_find_trivial_4(const void* a,const void* b,uint32_t x) noexcept{return find_value(a,b,x);}
const void* __stdcall __std_find_last_trivial_2(const void* a,const void* b,uint16_t x) noexcept{
  auto p=static_cast<const unsigned char*>(b);
  while(p!=a){
    p-=2;
    uint16_t v;
    memcpy(&v,p,2);
    if(v==x)return p;
  }
  return b;
}
size_t __stdcall __std_find_first_of_trivial_pos_1(const void* a,size_t n,const void* needle,size_t m) noexcept{
  auto p=static_cast<const unsigned char*>(a);
  for(size_t i=0;i<n;i++)if(memchr(needle,p[i],m))return i;
  return SIZE_MAX;
}
const void* __stdcall __std_search_1(const void* a,const void* b,const void* key,size_t n) noexcept{
  auto p=static_cast<const unsigned char*>(a);
  auto end=static_cast<const unsigned char*>(b);
  if(!n)return a;
  while(p!=end && size_t(end-p)>=n){
    if(!memcmp(p,key,n))return p;
    ++p;
  }
  return b;
}
void* __stdcall __std_remove_1(void* a,void* b,uint8_t x) noexcept{
  return std::remove(static_cast<uint8_t*>(a),static_cast<uint8_t*>(b),x);
}
}
