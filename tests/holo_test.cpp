#include "../native/preset.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
// FNV-1a over band+1 for every pixel (0 outside the layer), the same hash the designer wrote.
static unsigned hashBands(const signed char* band,int n){unsigned h=2166136261u;for(int i=0;i<n;++i){h^=(unsigned char)(band[i]+1);h*=16777619u;}return h;}
int main(int argc,char** argv){
    // rr4 codec: only used when a layer is holographic, round-trips, and rejects out-of-range values.
    Preset a{},b{};
    a.w=a.h=12;a.contrast=1150;a.amount=1000;a.opacity=100;resetCenter(a);
    for(int i=0;i<144;++i)a.mask[i]=i%3;
    char t[MaxText];
    unsigned n=encodeConfig(a,t,sizeof t); assert(n&&t[2]=='1');
    a.holo[1][0]=4;a.holo[1][1]=55;a.holo[1][2]=4095;a.holo[0][1]=7;
    n=encodeConfig(a,t,sizeof t); assert(n&&t[2]=='4'&&parseConfig(t,n,b));
    assert(!std::memcmp(a.holo,b.holo,sizeof a.holo)&&b.centerLinked==1&&b.centerMode==0);
    for(int i=0;i<144;++i)assert(b.mask[i]==a.mask[i]);
    a.holo[1][0]=6; assert(!encodeConfig(a,t,sizeof t)); a.holo[1][0]=4;
    a.holo[1][1]=101; assert(!encodeConfig(a,t,sizeof t)); a.holo[1][1]=55;
    // The holo block follows 19 fields, the fill block, the outline flag and the center block.
    n=encodeConfig(a,t,sizeof t); const unsigned at=4+38+12+2+10;
    std::string s(t,n); assert(!s.compare(at,12,"AAAHAAAEA3__"));
    s[at]='A';s[at+1]='G'; { Preset c{}; assert(!parseConfig(s.data(),s.size(),c)); } // palette 6
    s=std::string(t,n);s.resize(at+5); { Preset c{}; assert(!parseConfig(s.data(),s.size(),c)); }
    // Browser-generated holographic configs: the same code back from the native encoder, and the same bands.
    unsigned cases=0;
    for(int f=1;f<argc;++f){
        std::ifstream in(argv[f]); std::string line;
        while(std::getline(in,line)){
            if(line.empty())continue;
            std::istringstream row(line); std::string code; unsigned want[2];
            row>>code>>want[0]>>want[1];
            Preset p{}; assert(parsePreset(code.data(),code.size(),p));
            char again[MaxText]; unsigned m=encodeConfig(p,again,sizeof again);
            assert(m==code.size()&&!std::memcmp(again,code.data(),m));
            for(int layer=0;layer<2;++layer){
                if(!p.holo[layer][0]){assert(!want[layer]);continue;}
                unsigned char member[Limit*Limit]; signed char band[Limit*Limit];
                for(int i=0;i<p.w*p.h;++i)member[i]=p.mask[i]==1+layer||(p.centerStack==2&&p.mask[i]==4+layer);
                int bands=holoBands(member,p.w,p.h,p.holo[layer],band);
                for(int i=0;i<p.w*p.h;++i)assert(band[i]>=-1&&band[i]<bands&&(band[i]>=0)==!!member[i]);
                assert(hashBands(band,p.w*p.h)==want[layer]);
            }
            ++cases;
        }
    }
    std::printf("rr4 codec and %u native/browser holographic band tests: OK\n",cases);
}
