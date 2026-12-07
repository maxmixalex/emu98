#include "emu98/machine.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <chrono>
#include <filesystem>
#include <limits>
using namespace emu98;
namespace {
std::vector<u8> load(const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f||f.tellg()!=gii_sh4a.flash_bytes)throw Fault("invalid full flash file");std::vector<u8> v(gii_sh4a.flash_bytes);f.seekg(0);if(!f.read(reinterpret_cast<char*>(v.data()),v.size()))throw Fault("ROM read failed");return v;}
void output(const std::string& path,std::span<const u8> data,bool pbm=false){if(std::filesystem::exists(path))throw Fault("refusing to overwrite existing output: "+path);std::ofstream f(path,std::ios::binary);if(pbm)f<<"P4\n128 64\n";if(!f.write(reinterpret_cast<const char*>(data.data()),data.size()))throw Fault("output write failed");}
u64 num(const std::string& s){std::size_t end;auto n=std::stoull(s,&end,0);if(end!=s.size()||s.empty()||s.front()=='-')throw Fault("invalid unsigned number");return n;}
u32 address(const std::string& s){auto n=num(s);if(n>0xffffffff)throw Fault("address overflow");return u32(n);}
std::string json_string(std::string_view s){std::ostringstream o;o<<'"';for(unsigned char c:s){if(c=='"'||c=='\\')o<<'\\'<<char(c);else if(c<32)o<<'?';else o<<char(c);}o<<'"';return o.str();}
void command(Machine& m,const std::string& line){std::istringstream in(line);std::string cmd,a,b;in>>cmd;if(cmd.empty()||cmd[0]=='#')return;
    if(cmd=="status")std::cout<<m.status_json()<<'\n';
    else if(cmd=="wait"||cmd=="step"){if(!(in>>a))throw Fault("cycle count required");m.run(num(a));}
    else if(cmd=="tap"||cmd=="down"||cmd=="up"){if(!(in>>a))throw Fault("key required");m.key(a,cmd);}
    else if(cmd=="release-all")m.key("","release-all");
    else if(cmd=="frame"||cmd=="shot"){if(!(in>>a))throw Fault("output path required");output(a,m.lcd,cmd=="shot");}
    else if(cmd=="flash-save"){if(!(in>>a))throw Fault("output path required");output(a,m.flash_image());}
    else if(cmd=="peek"){if(!(in>>a>>b))throw Fault("address and width required");auto w=num(b);if(w!=1&&w!=2&&w!=4)throw Fault("invalid width");std::cout<<"{\"value\":"<<m.peek(address(a),unsigned(w))<<"}\n";}
    else if(cmd=="break"){if(!(in>>a))throw Fault("address required");m.set_breakpoint(address(a));}
    else if(cmd=="clear-break")m.clear_breakpoint();
    else throw Fault("unknown command: "+cmd);
}
}
int main(int argc,char**argv){try{if(argc<2||std::string_view(argv[1])=="--help"){std::cerr<<"usage: emu98-cli ROM [--cycles N] [--replay FILE|-] [--frame FILE] [--strict-mmio]\n";return argc<2?2:0;}std::string rom=argv[1],script,frame;u64 cycles=0;bool strict=false;for(int i=2;i<argc;++i){std::string a=argv[i];if(a=="--strict-mmio")strict=true;else{if(i+1==argc)throw Fault("missing argument: "+a);std::string v=argv[++i];if(a=="--cycles")cycles=num(v);else if(a=="--replay")script=v;else if(a=="--frame")frame=v;else throw Fault("unknown option: "+a);}}auto image=load(rom);Machine m(image,strict);try{auto start=std::chrono::steady_clock::now();m.run(cycles);if(!script.empty()){std::ifstream file;std::istream* in=&std::cin;if(script!="-"){file.open(script);if(!file)throw Fault("replay open failed");in=&file;}std::string line;while(std::getline(*in,line)){command(m,line);std::cout.flush();}}if(!frame.empty())output(frame,m.lcd);std::cout<<m.status_json()<<'\n';std::cerr<<"elapsed_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<'\n';return 0;}catch(const std::exception&e){std::cerr<<"{\"fault\":"<<json_string(e.what())<<",\"state\":"<<m.status_json()<<"}\n";return 1;}}catch(const std::exception&e){std::cerr<<"{\"error\":"<<json_string(e.what())<<"}\n";return 2;}}
