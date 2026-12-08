#include "engine.hpp"
#include "kernel.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
namespace fs=std::filesystem;
int main(int argc,char** argv){
 if(argc!=5){std::cerr<<"usage: pitaya-boot-probe app-root plaintext-executable TITLEID output-directory\n";return 2;}
 try{
   auto root=fs::canonical(argv[1]),input=fs::canonical(argv[2]),out=fs::absolute(argv[4]).lexically_normal();
   auto relative=input.lexically_relative(root);
   std::string title=argv[3];
   if(!fs::is_directory(root)||!fs::is_regular_file(input)||relative.empty()||relative.is_absolute()||*relative.begin()==".."||
       title.size()!=9||!std::all_of(title.begin(),title.end(),[](unsigned char c){return (c>='A'&&c<='Z')||(c>='0'&&c<='9');})){
     std::cerr<<"invalid input or title\n";return 2;
   }
   if(!fs::create_directory(out)){std::cerr<<"output must be a new directory\n";return 2;}
   fs::create_directory(out/"save");
   pitaya::engine::initialize(out/"engine.log");
   auto report=pitaya::engine::boot_local_guest(input,root/"sce_module",root,out/"save",title,pitaya::hle::AppBackend{});
   std::ofstream fault(out/"guest-faults.txt");fault<<pitaya::engine::diagnostic_snapshot(3);fault.close();
   std::ofstream result(out/"result.txt");result<<report<<'\n';result.close();
   // A clean return is not gameplay. Zero-frame homebrew is a valid boot fixture.
   const bool ok=report.starts_with("Execução local: status 0,");
   std::cout<<(ok?"guest returned normally":"guest failed or exited without a clean return")<<'\n';
   return ok?0:1;
 }catch(const std::exception&){std::cerr<<"probe setup failed\n";return 2;}
}
