#include "../native/preset.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <cmath>
int main(int argc,char** argv){
  int total=0;
  for(int i=1;i<argc;++i){std::ifstream f(argv[i]);std::string t((std::istreambuf_iterator<char>(f)),{});Preset p{};
    assert(parsePreset(t.data(),t.size(),p));float m[5][5];matrix(p,m,false);
    for(int r=0;r<256;r+=17)for(int g=0;g<256;g+=17)for(int b=0;b<256;b+=17){float v[3]={r/255.f,g/255.f,b/255.f},lum=.2126f*v[0]+.7152f*v[1]+.0722f*v[2];for(int k=0;k<3;++k){float out=m[4][k];for(int j=0;j<3;++j)out+=v[j]*m[j][k];float s=p.saturation/1000.f,a=p.amount/1000.f,c=p.contrast/1000.f;float expected=(1-a)*v[k]+a*(.5f+c*(.5f-(s*v[k]+(1-s)*lum))+p.bias[k]/1000.f);assert(std::abs(out-expected)<.00001f);++total;}}
    assert(!parsePreset("MZ",2,p));assert(!parsePreset(t.data(),5,p));t+="bad";assert(!parsePreset(t.data(),t.size(),p));
  }
  std::cout<<argc-1<<" presets parsed; "<<total<<" channel comparisons passed.\n";
}
