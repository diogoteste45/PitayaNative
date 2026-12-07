#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <deque>
#include <mutex>
#include <sstream>
#include <string>
namespace pitaya::engine {
// Bounded metadata only: never store guest memory, arguments, or file contents.
class DiagnosticState {
 struct Call{uint32_t library,nid,thread;uint64_t seq;};
 struct Module{unsigned active=0;uint64_t loads=0;};
 mutable std::mutex guard;
 std::array<Call,200> calls{};
 uint64_t count=0;
 std::map<std::string,Module> modules;
 std::deque<std::string> faults;
public:
 void hle(uint32_t library,uint32_t nid,uint32_t thread){
   std::lock_guard lock(guard);calls[count%calls.size()]={library,nid,thread,count+1};++count;
 }
 void fault(const std::string& text){std::lock_guard lock(guard);if(faults.size()==16)faults.pop_front();faults.push_back(text.substr(0,512));}
 std::string fault_text()const{std::lock_guard lock(guard);std::ostringstream out;for(auto& f:faults)out<<f<<'\n';return out.str();}
 void loaded(const std::string& name){
   std::lock_guard lock(guard);if(modules.size()>=64&&!modules.contains(name))return;
   auto& m=modules[name];++m.active;++m.loads;
 }
 void unloaded(const std::string& name){
   std::lock_guard lock(guard);auto it=modules.find(name);if(it!=modules.end()&&it->second.active)--it->second.active;
 }
 std::string hle_text()const{
   std::lock_guard lock(guard);std::ostringstream out;
   out<<"sequence\tthread\tlibrary NID\tfunction NID\n";
   for(uint64_t i=count>calls.size()?count-calls.size():0;i<count;++i){const auto& c=calls[i%calls.size()];out<<std::dec<<c.seq<<'\t'<<c.thread<<"\t0x"<<std::hex<<c.library<<"\t0x"<<c.nid<<'\n';}
   return out.str();
 }
 std::string modules_text()const{
   std::lock_guard lock(guard);std::ostringstream out;out<<"module\tactive handles\tsuccessful loads (process)\n";
   for(const auto& [name,m]:modules)out<<name<<'\t'<<m.active<<'\t'<<m.loads<<'\n';return out.str();
 }
};
}
