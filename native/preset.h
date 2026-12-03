#pragma once
// The preset is data, never executable code. All dimensions are physical pixels.
constexpr int Limit = 66, MaxText = 12000;
struct Preset {
    int w, h, x, y, contrast, saturation, amount, bias[3];
    int opacity, modulation, customOutline, outline[3], center[3]; // customOutline: 0 filter, 1 color, 2 glass (rr4)
    int separateOutline,outlineFilter[6];
    int fill[6]; // transparency, white blend, mode (0 filter, 1 color, 2 glass in rr4), red, green, blue
    // Center dot (rr3): 0 color / 1 filter / 2 glass (rr4), transparency, white blend,
    // placement (0 top, 1 stacked filter, 2 bottom), linked filter, and filter values.
    int centerMode, centerTransparency, centerWhite, centerStack, centerLinked, centerFilter[6];
    // rr4, for the fill, outline and center filters: tint red, green, blue (255 leaves a channel as is)
    // and hue shift in degrees (0 keeps the inverted colors).
    int extra[3][4];
    unsigned char mask[Limit * Limit]; // 0 empty, 1 filter, 2 outline, 3 color, 4 color over fill, 5 color over outline
};
struct Reader {
    const char* p;
    const char* end;
    void space() { while (p < end && (*p == ' ' || *p == '\r' || *p == '\n' || *p == '\t')) ++p; }
    bool word(const char* s) {
        space();
        while (*s) if (p == end || *p++ != *s++) return false;
        return p == end || *p == ' ' || *p == '\r' || *p == '\n' || *p == '\t';
    }
    bool number(int& v, int lo, int hi) {
        space();
        bool negative = p < end && *p == '-';
        if (negative) ++p;
        if (p == end || *p < '0' || *p > '9') return false;
        int n = 0;
        while (p < end && *p >= '0' && *p <= '9') {
            n = n * 10 + *p++ - '0';
            if (n > 100000) return false;
        }
        if (p < end && *p != ' ' && *p != '\r' && *p != '\n' && *p != '\t') return false;
        v = negative ? -n : n;
        return v >= lo && v <= hi;
    }
};
// Compact config: rr1: + 19 fixed-width base64url integers + pixel runs.
// A run digit encodes pixel value * 10 + run length - 1. No decompression library.
inline int digit(char c) {
    return c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a'+26:
        c>='0'&&c<='9'?c-'0'+52:c=='-'?62:c=='_'?63:-1;
}
// Defaults for the rr3 center dot and the rr4 filter settings.
inline void resetCenter(Preset& c) {
    c.centerMode=0;c.centerTransparency=0;c.centerWhite=0;c.centerStack=0;c.centerLinked=1;
    for(int& v:c.centerFilter)v=0;
    for(auto& f:c.extra){f[0]=f[1]=f[2]=255;f[3]=0;}
}
// rr4 adds glass as mode 2 and these four values per filter.
constexpr int ExtraMaximum[4]={255,255,255,359};
inline bool parseConfig(const char* text,unsigned n,Preset& c) {
    if(n<43 || n>MaxText || text[0]!='r'||text[1]!='r'||text[2]<'1'||text[2]>'4'||text[3]!=':') return false;
    int* fields[]={&c.w,&c.h,&c.x,&c.y,&c.contrast,&c.saturation,&c.amount,
        &c.bias[0],&c.bias[1],&c.bias[2],&c.opacity,&c.modulation,&c.customOutline,
        &c.outline[0],&c.outline[1],&c.outline[2],&c.center[0],&c.center[1],&c.center[2]};
    const int lo[]={1,1,-500,-500,100,0,0,-500,-500,-500,10,0,0,0,0,0,0,0,0};
    const int hi[]={Limit,Limit,500,500,1500,1500,1000,500,500,500,100,100,1,255,255,255,255,255,255};
    unsigned pos=4;
    for(int i=0;i<19;++i) {
        int a=digit(text[pos++]),b=digit(text[pos++]);
        if(a<0||b<0) return false;
        *fields[i]=lo[i]+64*a+b;
        if(*fields[i]>(i==12&&text[2]=='4'?2:hi[i])) return false;
    }
    for(int& v:c.fill)v=0;
    c.separateOutline=0;for(int& v:c.outlineFilter)v=0;
    resetCenter(c);
    if(text[2]>='2'){
        const int maximum[]={90,100,text[2]=='4'?2:1,255,255,255};
        if(n<57)return false;
        for(int i=0;i<6;++i){
            int a=digit(text[pos++]),b=digit(text[pos++]);
            if(a<0||b<0||64*a+b>maximum[i])return false;
            c.fill[i]=64*a+b;
        }
        if(text[pos++]!='A')return false;
        c.separateOutline=digit(text[pos++]);
        if(c.separateOutline<0||c.separateOutline>1)return false;
        if(c.separateOutline){
            if(n<69)return false;
            for(int i=0;i<6;++i){
                int a=digit(text[pos++]),b=digit(text[pos++]);
                int v=lo[4+i]+64*a+b;
                if(a<0||b<0||v>hi[4+i])return false;
                c.outlineFilter[i]=v;
            }
        }
    }
    if(text[2]>='3'){
        // mode, transparency, white blend, stack, linked; then the filter when unlinked.
        const int maximum[]={text[2]=='4'?2:1,90,100,2,1};
        int* values[]={&c.centerMode,&c.centerTransparency,&c.centerWhite,&c.centerStack,&c.centerLinked};
        if(pos+10>n)return false;
        for(int i=0;i<5;++i){
            int a=digit(text[pos++]),b=digit(text[pos++]);
            if(a<0||b<0||64*a+b>maximum[i])return false;
            *values[i]=64*a+b;
        }
        if(!c.centerLinked){
            if(pos+12>n)return false;
            for(int i=0;i<6;++i){
                int a=digit(text[pos++]),b=digit(text[pos++]);
                int v=lo[4+i]+64*a+b;
                if(a<0||b<0||v>hi[4+i])return false;
                c.centerFilter[i]=v;
            }
        }
    }
    if(text[2]=='4'){
        // Fill, outline and center filters: tint red, green, blue, then hue shift.
        if(pos+24>n)return false;
        for(int i=0;i<12;++i){
            int a=digit(text[pos++]),b=digit(text[pos++]);
            if(a<0||b<0||64*a+b>ExtraMaximum[i%4])return false;
            c.extra[i/4][i%4]=64*a+b;
        }
    }
    int used=0,total=c.w*c.h; bool any=false;
    while(pos<n) {
        int d=digit(text[pos++]);
        if(d<0||d>=60||used+d%10+1>total) return false;
        int k=d/10; any|=k!=0;
        for(int j=0;j<d%10+1;++j) c.mask[used++]=(unsigned char)k;
    }
    return any&&used==total;
}
inline bool parsePreset(const char* text, unsigned n, Preset& c) {
    if (!n || n > MaxText) return false;
    if(n>=4 && text[0]=='r' && text[1]=='r' && text[2]>='1' && text[2]<='4' && text[3]==':') return parseConfig(text,n,c);
    for(int& v:c.fill)v=0;
    c.separateOutline=0;for(int& v:c.outlineFilter)v=0;
    resetCenter(c);
    Reader r{text, text+n};
    int version;
    if (!r.word("rreticle") || !r.number(version,1,1) ||
        !r.word("size") || !r.number(c.w,1,Limit) || !r.number(c.h,1,Limit) ||
        !r.word("offset") || !r.number(c.x,-500,500) || !r.number(c.y,-500,500) ||
        !r.word("filter") || !r.number(c.contrast,100,1500) ||
        !r.number(c.saturation,0,1500) || !r.number(c.amount,0,1000)) return false;
    for (int& b : c.bias) if (!r.number(b,-500,500)) return false;
    if (!r.word("outline") || !r.number(c.opacity,10,100) ||
        !r.number(c.modulation,0,100) || !r.number(c.customOutline,0,1)) return false;
    for (int& v : c.outline) if (!r.number(v,0,255)) return false;
    if (!r.word("center")) return false;
    for (int& v : c.center) if (!r.number(v,0,255)) return false;
    if (!r.word("mask")) return false;
    bool any = false;
    for (int y=0; y<c.h; ++y) {
        r.space();
        for (int x=0; x<c.w; ++x) {
            if (r.p == r.end) return false;
            char k = *r.p++;
            unsigned char v = k=='.'?0:k=='I'?1:k=='O'?2:k=='C'?3:k=='B'?4:k=='P'?5:255;
            if (v==255) return false;
            c.mask[y*c.w+x] = v;
            any |= v!=0;
        }
        if (r.p < r.end && *r.p!='\n' && *r.p!='\r') return false;
    }
    r.space();
    return any && r.p == r.end;
}
// Encode a validated preset using the same compact format as the web editor.
inline unsigned encodeConfig(const Preset& c,char* out,unsigned cap) {
    const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    const int fields[]={c.w,c.h,c.x,c.y,c.contrast,c.saturation,c.amount,c.bias[0],c.bias[1],c.bias[2],c.opacity,c.modulation,c.customOutline,c.outline[0],c.outline[1],c.outline[2],c.center[0],c.center[1],c.center[2]};
    const int lo[]={1,1,-500,-500,100,0,0,-500,-500,-500,10,0,0,0,0,0,0,0,0};
    if(cap<43 || c.w<1 || c.h<1 || c.w>Limit || c.h>Limit) return 0;
    unsigned n=0;
    out[n++]='r';out[n++]='r';out[n++]='1';out[n++]=':';
    for(int i=0;i<19;++i) {
        int v=fields[i]-lo[i];if(v<0||v>4095||(i==12&&v>2))return 0;
        out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];
    }
    bool rr4=c.fill[2]==2||c.customOutline==2||c.centerMode==2;
    for(auto& f:c.extra)rr4|=f[0]!=255||f[1]!=255||f[2]!=255||f[3]!=0;
    bool center=rr4||c.centerMode||c.centerTransparency||c.centerWhite||c.centerStack||!c.centerLinked;
    bool extended=c.separateOutline!=0||center;
    for(int v:c.fill)extended|=v!=0;
    if(extended){
        if(cap<n+14+(c.separateOutline?12:0))return 0;
        out[2]=rr4?'4':center?'3':'2';
        for(int v:c.fill){if(v<0||v>255)return 0;out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];}
        out[n++]='A';out[n++]=alphabet[c.separateOutline?1:0];
        if(c.separateOutline)for(int i=0;i<6;++i){
            int v=c.outlineFilter[i]-lo[4+i];if(v<0||v>4095)return 0;
            out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];
        }
    }
    if(center){
        const int values[]={c.centerMode,c.centerTransparency,c.centerWhite,c.centerStack,c.centerLinked};
        const int maximum[]={rr4?2:1,90,100,2,1};
        if(cap<n+10+(c.centerLinked?0:12))return 0;
        for(int i=0;i<5;++i){if(values[i]<0||values[i]>maximum[i])return 0;out[n++]=alphabet[values[i]/64];out[n++]=alphabet[values[i]%64];}
        if(!c.centerLinked)for(int i=0;i<6;++i){
            int v=c.centerFilter[i]-lo[4+i];if(v<0||v>4095)return 0;
            out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];
        }
    }
    if(rr4){
        if(cap<n+24)return 0;
        for(int i=0;i<12;++i){int v=c.extra[i/4][i%4];if(v<0||v>ExtraMaximum[i%4])return 0;out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];}
    }
    bool any=false;int total=c.w*c.h;
    for(int i=0;i<total;) {
        int v=c.mask[i],run=1;if(v>5||n>=cap)return 0;
        any|=v!=0;
        while(run<10&&i+run<total&&c.mask[i+run]==v)++run;
        out[n++]=alphabet[v*10+run-1];i+=run;
    }
    return any?n:0;
}
// Cosine and sine of whole degrees without a math library: exact at multiples of 90, polynomial between.
inline void turn(int degrees,float& c,float& s) {
    const int d=(degrees%360+360)%360, q=d/90;
    const float x=(d%90)*0.017453292519943295f, x2=x*x;
    const float sn=x*(1-x2/6*(1-x2/20*(1-x2/42*(1-x2/72*(1-x2/110)))));
    const float cs=1-x2/2*(1-x2/12*(1-x2/30*(1-x2/56*(1-x2/90*(1-x2/132)))));
    c=q==0?cs:q==1?-sn:q==2?-cs:sn;
    s=q==0?sn:q==1?cs:q==2?-sn:-cs;
}
// Each input channel's color detail (the channel minus its brightness), turned around the gray axis in
// BT.709's Cb/Cr plane. Rows are input channels. A half turn is plain inversion of the color detail.
inline void hueTurn(int degrees,float (&h)[3][3]) {
    const float lum[3]={.2126f,.7152f,.0722f};
    float c,s; turn(degrees,c,s);
    for (int i=0;i<3;++i) {
        const float cb=((i==2)-lum[i])/1.8556f, cr=((i==0)-lum[i])/1.5748f;
        const float red=1.5748f*(s*cb+c*cr), blue=1.8556f*(c*cb-s*cr);
        h[i][0]=red; h[i][2]=blue; h[i][1]=-(lum[0]*red+lum[2]*blue)/lum[1];
    }
}
// Glass (mode 2 for the fill, outline or center dot). Kind 0 is the clear fill with a faint sapphire tint;
// kinds 1, 2 and 3 are outline or center dot pixels whose edge faces up or left (catching light), down or
// right (in shade), or along the other diagonal.
inline void glassMatrix(float (&m)[5][5],int kind) {
    const float gain[4][3]={{.96f,.99f,1.05f},{.58f,.58f,.58f},{.5f,.5f,.5f},{.8f,.8f,.8f}};
    const float lift[4][3]={{.02f,.02f,.02f},{.41f,.42f,.45f},{-.01f,0,.03f},{.11f,.12f,.15f}};
    for (auto& row:m) for (float& v:row) v=0;
    for (int j=0;j<3;++j) { m[j][j]=gain[kind][j]; m[4][j]=lift[kind][j]; }
    m[3][3]=m[4][4]=1;
}
// A glass outline or center dot pixel shows the scene just past the shape's edge, as a mirror on that edge
// would. The nearest empty pixel within 3 px (outside the grid counts as empty) gives the edge's outward
// direction and distance r; that direction's window samples the scene 1 px (r = 1) or 3 px (r > 1) further
// out. grid: nonzero for every reticle pixel (outline) or every center dot pixel (center dot).
// Returns direction * 2 + (r > 1), 0-15.
constexpr int GlassDirections[8][2]={{-1,-1},{0,-1},{1,-1},{-1,0},{1,0},{-1,1},{0,1},{1,1}};
constexpr int GlassKind[8]={1,1,3,1,2,3,2,2};
inline int glassRim(const unsigned char* grid,int w,int h,int x,int y) {
    for (int r=1;r<=3;++r) {
        int best=-1,nearest=99;
        for (int dy=-r;dy<=r;++dy) for (int dx=-r;dx<=r;++dx) {
            const int ax=dx<0?-dx:dx, ay=dy<0?-dy:dy, qx=x+dx, qy=y+dy;
            if ((ax!=r&&ay!=r) || (qx>=0&&qy>=0&&qx<w&&qy<h&&grid[qy*w+qx])) continue;
            if (ax+ay<nearest) { nearest=ax+ay; best=((dy>0)-(dy<0)+1)*3+(dx>0)-(dx<0)+1; }
        }
        if (best>=0) return (best<4?best:best-1)*2+(r>1);
    }
    return 2;
}
// Layer: 0 fill, 1 outline, 2 center dot.
inline void matrix(const Preset& c, float (&m)[5][5], int layer) {
    if ((layer==0&&c.fill[2]==2)||(layer==1&&c.customOutline==2)||(layer==2&&c.centerMode==2)) { glassMatrix(m,layer==0?0:3); return; }
    for (auto& row:m) for (float& v:row) v=0;
    const float lum[3]={.2126f,.7152f,.0722f};
    const int fillFilter[]={c.contrast,c.saturation,c.amount,c.bias[0],c.bias[1],c.bias[2]};
    const int which=(layer==1&&c.separateOutline)?1:(layer==2&&!c.centerLinked)?2:0;
    const int* f=which==1?c.outlineFilter:which==2?c.centerFilter:fillFilter;
    const int* e=c.extra[which];
    float k=f[0]/1000.f, s=f[1]/1000.f, a=f[2]/1000.f, tint[3]={e[0]/255.f,e[1]/255.f,e[2]/255.f}, h[3][3];
    // Inverted brightness, scaled by the tint, plus the scene's color detail turned by the hue shift.
    // With no tint and no shift this is the original filter. White blend values are still parsed for
    // compatibility, but they no longer change the colors.
    hueTurn(180+e[3],h);
    for (int i=0;i<3;++i) for (int j=0;j<3;++j)
        m[i][j]=(-k*lum[i]*tint[j]+k*s*h[i][j])*a+(i==j?1-a:0);
    for (int j=0;j<3;++j) m[4][j]=((1+k)*.5f*tint[j]+f[3+j]/1000.f)*a;
    m[3][3]=m[4][4]=1;
}

// Center dot stacked on a layer: apply that layer (at its opacity) first,
// then the center filter. Row-vector order, so the product is under * center.
inline void stackedMatrix(const Preset& c, float (&m)[5][5], int under) {
    float u[5][5], t[5][5];
    matrix(c,u,under); matrix(c,t,2);
    const float alpha=(under==1?c.opacity:100-c.fill[0])/100.f;
    for (int i=0;i<5;++i) for (int j=0;j<5;++j) u[i][j]=u[i][j]*alpha+(i==j?1-alpha:0);
    for (int i=0;i<5;++i) for (int j=0;j<5;++j) {
        float v=0; for (int k=0;k<5;++k) v+=u[i][k]*t[k][j];
        m[i][j]=v;
    }
}

// Put the original mask and current tray overrides in the fragment so that
// hidden layers can be enabled again in the editor.
inline unsigned configureUrl(const Preset& preset, int resize, unsigned layers, char* url, unsigned capacity) {
    constexpr char prefix[] = "https://rreticle.github.io/#config=";
    const int width = preset.w + resize, height = preset.h + resize;
    // Reserve the largest possible suffix: &w=66&h=66&layers=7 and a terminator.
    constexpr unsigned suffixCapacity = sizeof("&w=66&h=66&layers=7");
    unsigned pos = sizeof(prefix) - 1;
    if (width < 1 || width > Limit || height < 1 || height > Limit || layers > 7 ||
        capacity <= pos + suffixCapacity) return 0;
    for (unsigned i = 0; i < pos; ++i) url[i] = prefix[i];
    const unsigned size = encodeConfig(preset, url + pos, capacity - pos - suffixCapacity);
    if (!size) return 0;
    pos += size;
    auto append = [&](const char* s) { while (*s) url[pos++] = *s++; };
    auto number = [&](int value) {
        if (value >= 100) url[pos++] = char('0' + value / 100);
        if (value >= 10) url[pos++] = char('0' + value / 10 % 10);
        url[pos++] = char('0' + value % 10);
    };
    append("&w="); number(width);
    append("&h="); number(height);
    append("&layers="); number(layers);
    url[pos] = 0;
    return pos;
}
