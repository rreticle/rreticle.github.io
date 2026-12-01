#include "../native/preset.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
static std::string read(const char* path){std::ifstream f(path);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){
  assert(argc%2==1); unsigned count=0;
  for(int i=1;i<argc;i+=2){auto text=read(argv[i]),code=read(argv[i+1]);Preset a{},b{};
    assert(parsePreset(text.data(),text.size(),a));assert(parsePreset(code.data(),code.size(),b));
    assert(!std::memcmp(&a,&b,sizeof(a)));assert(!parsePreset(code.data(),code.size()-1,b));
    auto malformed=code;malformed[42]='!';assert(!parsePreset(malformed.data(),malformed.size(),b));
    malformed=code;malformed[4]='_';assert(!parsePreset(malformed.data(),malformed.size(),b));
    malformed=code+"A";assert(!parsePreset(malformed.data(),malformed.size(),b));++count;
  } std::cout<<count<<" native/browser config equivalence tests passed.\n";
}
