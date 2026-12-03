#include "../native/preset.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
// FNV-1a over each pixel's glass window (key + 1, or 0 when the pixel is not a glass pixel of that layer).
static unsigned hashRim(const signed char* rim,int n){unsigned h=2166136261u;for(int i=0;i<n;++i){h^=(unsigned char)(rim[i]+1);h*=16777619u;}return h;}
int main(int argc,char** argv){
    // rr4 only when glass, a tint or a hue shift is used; it round-trips and rejects out-of-range values.
    Preset a{},b{};
    a.w=a.h=12;a.contrast=1150;a.amount=1000;a.opacity=100;resetCenter(a);
    for(int i=0;i<144;++i)a.mask[i]=i%3;
    char t[MaxText];
    unsigned n=encodeConfig(a,t,sizeof t); assert(n&&t[2]=='1');
    a.customOutline=2;a.extra[1][3]=270;a.extra[2][0]=17;
    n=encodeConfig(a,t,sizeof t); assert(n&&t[2]=='4'&&parseConfig(t,n,b));
    assert(!std::memcmp(a.extra,b.extra,sizeof a.extra)&&b.customOutline==2&&b.centerLinked==1);
    for(int i=0;i<144;++i)assert(b.mask[i]==a.mask[i]);
    a.extra[1][3]=360; assert(!encodeConfig(a,t,sizeof t)); a.extra[1][3]=270;
    a.customOutline=3; assert(!encodeConfig(a,t,sizeof t)); a.customOutline=2;
    n=encodeConfig(a,t,sizeof t);
    { std::string s(t,n); s[2]='3'; Preset c{}; assert(!parseConfig(s.data(),s.size(),c)); } // glass needs rr4
    // A glass center dot is rr4 too, and mode 2 is refused in an rr3 center block.
    { Preset c=a; c.customOutline=0; for(auto& e:c.extra){e[0]=e[1]=e[2]=255;e[3]=0;} c.centerMode=2;
      char u[MaxText]; unsigned m=encodeConfig(c,u,sizeof u); Preset d{}; assert(m&&u[2]=='4'&&parseConfig(u,m,d)&&d.centerMode==2);
      c.centerMode=3; assert(!encodeConfig(c,u,sizeof u));
      c.centerMode=1; m=encodeConfig(c,u,sizeof u); assert(m&&u[2]=='3');
      std::string s(u,m); s[4+38+12+2]='A'; s[4+38+12+2+1]='C'; assert(!parseConfig(s.data(),s.size(),d)); }
    // The rr4 block follows 19 fields, the fill block, the outline flag and the center block.
    const unsigned at=4+38+12+2+10;
    { std::string s(t,n); assert(!s.compare(at+8,8,"D_D_D_EO")); s[at+14]='F'; s[at+15]='o'; Preset c{}; assert(!parseConfig(s.data(),s.size(),c)); } // hue 360
    // With no tint and no hue shift, the filter is the original one.
    { Preset c=a; c.customOutline=0; resetCenter(c); float m[5][5]; matrix(c,m,0);
      const float lum[3]={.2126f,.7152f,.0722f},k=1.15f;
      for(int i=0;i<3;++i)for(int j=0;j<3;++j)assert(std::fabs(m[i][j]+k*lum[i])<1e-5f); }
    // Browser-generated configs: the same code back from the native encoder, the same glass window for every
    // outline and center dot pixel, and the same filter matrices (to float precision).
    unsigned cases=0;
    for(int f=1;f<argc;++f){
        std::ifstream in(argv[f]); std::string line;
        while(std::getline(in,line)){
            if(line.empty())continue;
            std::istringstream row(line); std::string code; unsigned want,wantDot; row>>code>>want>>wantDot;
            Preset p{}; assert(parsePreset(code.data(),code.size(),p));
            char again[MaxText]; unsigned m=encodeConfig(p,again,sizeof again);
            assert(m==code.size()&&!std::memcmp(again,code.data(),m));
            signed char rim[Limit*Limit];
            for(int i=0;i<p.w*p.h;++i){
                const bool outline=p.mask[i]==2||(p.centerStack==2&&p.mask[i]==5);
                rim[i]=p.customOutline==2&&outline?(signed char)glassRim(p.mask,p.w,p.h,i%p.w,i/p.w):-1;
            }
            assert(hashRim(rim,p.w*p.h)==want);
            // The center dot's edges are its own: only center dot pixels count as filled.
            unsigned char dot[Limit*Limit];
            for(int i=0;i<p.w*p.h;++i)dot[i]=p.mask[i]>=3;
            for(int i=0;i<p.w*p.h;++i)rim[i]=p.centerMode==2&&dot[i]?(signed char)glassRim(dot,p.w,p.h,i%p.w,i/p.w):-1;
            assert(hashRim(rim,p.w*p.h)==wantDot);
            for(int layer=0;layer<3;++layer){
                float mx[5][5]; matrix(p,mx,layer);
                for(int i:{0,1,2,4})for(int j=0;j<3;++j){double v;row>>v;assert(std::fabs(mx[i][j]-v)<2e-4);}
            }
            ++cases;
        }
    }
    std::printf("rr4 codec and %u native/browser glass and filter tests: OK\n",cases);
}
