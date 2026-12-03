#include "../native/preset.h"
#include <cassert>
#include <cstdio>
#include <cmath>
int main(){
    Preset a{},b{};
    a.w=a.h=12;a.contrast=1000;a.saturation=1000;a.amount=1000;a.opacity=60;a.modulation=60;
    a.center[0]=114;a.center[1]=239;a.center[2]=180;resetCenter(a);
    for(int i=0;i<144;++i)a.mask[i]=i%6;
    char t[MaxText];
    // Default center: stays rr1 for backwards compatibility.
    unsigned n=encodeConfig(a,t,sizeof t); assert(n&&t[2]=='1'&&parseConfig(t,n,b)&&b.centerLinked==1&&b.centerMode==0);
    // Filtered, stacked, unlinked center: rr3 roundtrip.
    a.centerMode=1;a.centerTransparency=25;a.centerWhite=10;a.centerStack=1;a.centerLinked=0;
    int f[6]={1250,800,900,-120,40,300};for(int i=0;i<6;++i)a.centerFilter[i]=f[i];
    n=encodeConfig(a,t,sizeof t); assert(n&&t[2]=='3');
    b={}; assert(parseConfig(t,n,b));
    assert(b.centerMode==1&&b.centerTransparency==25&&b.centerWhite==10&&b.centerStack==1&&b.centerLinked==0);
    for(int i=0;i<6;++i)assert(b.centerFilter[i]==f[i]);
    for(int i=0;i<144;++i)assert(b.mask[i]==a.mask[i]);
    // Linked center with separate outline: rr3 without the center filter block.
    a.centerLinked=1;a.separateOutline=1;int o[6]={900,0,1000,0,0,0};for(int i=0;i<6;++i)a.outlineFilter[i]=o[i];
    n=encodeConfig(a,t,sizeof t); b={}; assert(n&&t[2]=='3'&&parseConfig(t,n,b)&&b.separateOutline==1&&b.outlineFilter[0]==900&&b.centerLinked==1);
    a.centerStack=2;
    n=encodeConfig(a,t,sizeof t);b={};assert(n&&parseConfig(t,n,b)&&b.centerStack==2);
    assert(b.mask[4]==4&&b.mask[5]==5);
    // Corrupted center block is rejected.
    t[4+38+12+2+12+3]='*'; b={}; assert(!parseConfig(t,n,b));
    // Stacked matrix equals applying the under layer (at its opacity) then the center filter.
    a.centerLinked=0;a.fill[0]=20;
    float s[5][5],u[5][5],c[5][5];stackedMatrix(a,s,0);matrix(a,u,0);matrix(a,c,2);
    float px[3]={.2f,.6f,.9f},mid[3],want[3],got[3];
    for(int j=0;j<3;++j){float v=u[4][j];for(int i=0;i<3;++i)v+=px[i]*u[i][j];mid[j]=.8f*v+.2f*px[j];}
    for(int j=0;j<3;++j){float v=c[4][j],w=s[4][j];for(int i=0;i<3;++i){v+=mid[i]*c[i][j];w+=px[i]*s[i][j];}want[j]=v;got[j]=w;}
    for(int j=0;j<3;++j)assert(std::fabs(want[j]-got[j])<1e-4f);
    puts("rr3 codec and stacked matrix: OK");
}
