#include "kernel.hpp"
#include <cstring>
#include <thread>
using namespace pitaya::hle;
int main(){
 Kernel k(65536);auto call=[&](uint32_t n,std::initializer_list<uint32_t> a){return uint32_t(k.imports.invoke(n,{a.begin(),a.size()}));};
 auto word=[&](uint32_t p){auto b=k.memory.view(p,4);return uint32_t(b[0])|uint32_t(b[1])<<8|uint32_t(b[2])<<16|uint32_t(b[3])<<24;};
 if(call(0x8E5A06C5,{uint32_t(-37)})!=37||call(0xBCEA304B,{123})!=123)return 11;
 auto p=call(0x775A0CB2,{128});auto out=call(0x775A0CB2,{32});if(!p||!out)return 1;
 auto str=[&](const char* s){std::memcpy(k.memory.view(p,std::strlen(s)+1).data(),s,std::strlen(s)+1);};
 str("  -0x7fZ");if(call(0x181827ED,{p,out,0})!=uint32_t(-127)||word(out)!=p+7)return 2;
 str("4294967296!");if(call(0xF34AE312,{p,out,10})!=UINT32_MAX||word(out)!=p+10)return 3;
 auto e=call(0x9E248B76,{});if(word(e)!=34)return 4;
 str("  +q");if(call(0x181827ED,{p,out,10})||word(out)!=p)return 5;
 str("abcabc");if(call(0xB9336E16,{p,'b'})!=p+1||call(0xCEFDD143,{p,'b'})!=p+4||call(0xB9336E16,{p,0})!=p+6)return 6;
 if(call(0x9F87712D,{out,p,8})!=out||k.memory.view(out,8)[7])return 7;
 auto resized=call(0x006B54BA,{p,256});if(!resized||k.memory.view(resized,7)[5]!='c')return 8;
 if(call(0x006B54BA,{resized,0})||call(0x5B9BB802,{resized})==0)return 9;
 bool threadOk=false;std::thread t([&]{auto te=call(0x9E248B76,{});threadOk=te!=e&&word(te)==0;k.clear_thread_errno();});t.join();if(!threadOk||word(e)!=34)return 10;
}
