#pragma once
#include <string>
#include <vector>
namespace jakcraft {
void controls(bool enabled, bool focused);
inline constexpr float unit=6144.f;
int actor(int pid,int flags,const float* point,float* result);
void describe(int pid,const char* type,const float* hp);
bool mouseActive();
void motion(float dx,float dy);
void button(int code,bool down);
void scroll(int delta);
void origin(const float* xyz);
void connected(bool storm);
void disconnected();
void incoming(const std::string& json);
std::vector<std::string> outgoing();
int tick(int op,float* value,const float* aux);
}