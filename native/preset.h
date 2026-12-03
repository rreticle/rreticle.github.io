#pragma once
// The preset is data, never executable code. All dimensions are physical pixels.
constexpr int Limit = 66, MaxText = 12000;
struct Preset {
    int w, h, x, y, contrast, saturation, amount, bias[3];
    int opacity, modulation, customOutline, outline[3], center[3];
    int separateOutline,outlineFilter[6];
    int fill[6]; // transparency, white blend, custom flag, red, green, blue
    // Center dot (rr3): 0 color / 1 filter, transparency, white blend,
    // placement (0 top, 1 stacked filter, 2 bottom), linked filter, and filter values.
    int centerMode, centerTransparency, centerWhite, centerStack, centerLinked, centerFilter[6];
    // Holographic fill and outline (rr4): palette (0 off, 1-5), turbulence 0-100, seed 0-4095.
    int holo[2][3];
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
inline void resetCenter(Preset& c) {
    c.centerMode=0;c.centerTransparency=0;c.centerWhite=0;c.centerStack=0;c.centerLinked=1;
    for(int& v:c.centerFilter)v=0;
    for(auto& layer:c.holo)for(int& v:layer)v=0;
}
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
        if(*fields[i]>hi[i]) return false;
    }
    for(int& v:c.fill)v=0;
    c.separateOutline=0;for(int& v:c.outlineFilter)v=0;
    resetCenter(c);
    if(text[2]>='2'){
        constexpr int maximum[]={90,100,1,255,255,255};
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
        constexpr int maximum[]={1,90,100,2,1};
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
        // Fill, then outline: palette, turbulence, seed.
        constexpr int maximum[]={5,100,4095};
        if(pos+12>n)return false;
        for(int i=0;i<6;++i){
            int a=digit(text[pos++]),b=digit(text[pos++]);
            if(a<0||b<0||64*a+b>maximum[i%3])return false;
            c.holo[i/3][i%3]=64*a+b;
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
        int v=fields[i]-lo[i];if(v<0||v>4095)return 0;
        out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];
    }
    bool holo=c.holo[0][0]||c.holo[1][0];
    bool center=holo||c.centerMode||c.centerTransparency||c.centerWhite||c.centerStack||!c.centerLinked;
    bool extended=c.separateOutline!=0||center;
    for(int v:c.fill)extended|=v!=0;
    if(extended){
        if(cap<n+14+(c.separateOutline?12:0))return 0;
        out[2]=holo?'4':center?'3':'2';
        for(int v:c.fill){if(v<0||v>255)return 0;out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];}
        out[n++]='A';out[n++]=alphabet[c.separateOutline?1:0];
        if(c.separateOutline)for(int i=0;i<6;++i){
            int v=c.outlineFilter[i]-lo[4+i];if(v<0||v>4095)return 0;
            out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];
        }
    }
    if(center){
        const int values[]={c.centerMode,c.centerTransparency,c.centerWhite,c.centerStack,c.centerLinked};
        constexpr int maximum[]={1,90,100,2,1};
        if(cap<n+10+(c.centerLinked?0:12))return 0;
        for(int i=0;i<5;++i){if(values[i]<0||values[i]>maximum[i])return 0;out[n++]=alphabet[values[i]/64];out[n++]=alphabet[values[i]%64];}
        if(!c.centerLinked)for(int i=0;i<6;++i){
            int v=c.centerFilter[i]-lo[4+i];if(v<0||v>4095)return 0;
            out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];
        }
    }
    if(holo){
        constexpr int maximum[]={5,100,4095};
        if(cap<n+12)return 0;
        for(int i=0;i<6;++i){int v=c.holo[i/3][i%3];if(v<0||v>maximum[i%3])return 0;out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];}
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
// Layer: 0 fill, 1 outline, 2 center dot. A holographic band passes its own tint in place of the RGB bias.
inline void matrix(const Preset& c, float (&m)[5][5], int layer, const int* tint=nullptr) {
    for (auto& row:m) for (float& v:row) v=0;
    const float lum[3]={.2126f,.7152f,.0722f};
    const int fillFilter[]={c.contrast,c.saturation,c.amount,c.bias[0],c.bias[1],c.bias[2]};
    const int* f=(layer==1&&c.separateOutline)?c.outlineFilter:(layer==2&&!c.centerLinked)?c.centerFilter:fillFilter;
    float k=f[0]/1000.f, s=f[1]/1000.f, a=f[2]/1000.f;
    // White blend values are still parsed for compatibility, but they no longer change the colors.
    for (int i=0;i<3;++i) for (int j=0;j<3;++j)
        m[i][j]=-k*(lum[i]*(1-s)+(i==j?s:0))*a+(i==j?1-a:0);
    const int* bias=tint?tint:f+3;
    for (int j=0;j<3;++j) m[4][j]=((1+k)*.5f+bias[j]/1000.f)*a;
    m[3][3]=m[4][4]=1;
}
// Holographic layers (rr4). The fill or outline is split into color bands, one overlay window per band,
// each using the layer's filter with its own tint. A tint is the band's color minus mid gray, so over a
// mid-gray background the band shows exactly that color. Integer math only: the designer runs a
// line-for-line port, so both give every pixel the same band.
constexpr int MaxBands = 8;
struct HoloPalette { int pattern, bands, tint[MaxBands][3]; };
// Pattern: 0 diagonal sweep, 1 bottom to top, 2 center to tips, 3 around the center, 4 left to right.
constexpr HoloPalette HoloPalettes[5] = {
    {0,6,{{351,151,-265},{308,-45,10},{190,-167,159},{-96,-104,300},{-269,33,273},{-324,202,139}}}, // Iridescent
    {1,5,{{-178,331,14},{-280,241,151},{-100,49,276},{69,-143,269},{288,-190,25}}}, // Aurora
    {2,5,{{41,-390,190},{182,-335,135},{316,-245,61},{410,-100,41},{441,347,-202}}}, // Plasma
    {3,8,{{386,-218,-265},{422,190,-253},{147,292,-190},{-253,253,2},{-292,214,351},{-225,-33,375},{14,-155,359},{233,-182,206}}}, // Diffraction
    {4,7,{{378,-249,-273},{441,41,-304},{425,324,-265},{-218,253,-124},{-273,57,378},{-210,-210,316},{41,-218,316}}}, // Refraction
};
inline unsigned holoHash(unsigned x, unsigned y, unsigned s) {
    unsigned v = x*374761393u + y*668265263u + s*2246822519u;
    v = (v ^ (v >> 13)) * 1274126177u;
    return (v ^ (v >> 16)) & 0xffff;
}
// Smoothed value noise; coordinates in 16.16 fixed point, result 0-65535.
inline unsigned holoNoise(unsigned px, unsigned py, unsigned s) {
    typedef unsigned long long u64;
    const unsigned ix = px >> 16, iy = py >> 16, fx = px & 0xffff, fy = py & 0xffff;
    const u64 sx = ((u64)((fx*fx) >> 16) * (196608 - 2*fx)) >> 16, sy = ((u64)((fy*fy) >> 16) * (196608 - 2*fy)) >> 16;
    const u64 top = ((u64)holoHash(ix,iy,s)*(65536-sx) + (u64)holoHash(ix+1,iy,s)*sx) >> 16;
    const u64 bottom = ((u64)holoHash(ix,iy+1,s)*(65536-sx) + (u64)holoHash(ix+1,iy+1,s)*sx) >> 16;
    return (unsigned)((top*(65536-sy) + bottom*sy) >> 16);
}
inline unsigned holoFbm(unsigned px, unsigned py, unsigned s) {
    return (holoNoise(px,py,s)*42598u + holoNoise(2*px+340787, 2*py+85197, s+7)*22938u) >> 16;
}
// Turbulence field: noise sampled through two other noise fields (domain warping), features about 9 px.
inline unsigned holoWarp(int x, int y, int seed) {
    const unsigned px = x*65536u/9, py = y*65536u/9, s = seed*16u;
    const unsigned qx = holoFbm(px,py,s), qy = holoFbm(px+340787,py+85197,s+1);
    return holoFbm(px+3*qx, py+3*qy, s+2);
}
inline int holoSqrt(int n) {
    int r = 0, b = 1 << 30;
    while (b > n) b >>= 2;
    while (b) { if (n >= r+b) { n -= r+b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}
// Position around the center, 0-65535 for a full turn counterclockwise from the right (a diamond angle).
inline int holoTurn(int dx, int dy) {
    if (!dx && !dy) return 0;
    if (dy >= 0) return dx > 0 ? dy*16384/(dx+dy) : 16384 + (-dx)*16384/(dy-dx);
    return dx < 0 ? 32768 + (-dy)*16384/(-dx-dy) : 49152 + dx*16384/(dx-dy);
}
// member: nonzero where the pixel belongs to the layer. band: receives each pixel's band, or -1.
// holo: palette 1-5, turbulence, seed. Returns the number of bands.
inline int holoBands(const unsigned char* member, int w, int h, const int* holo, signed char* band) {
    const HoloPalette& p = HoloPalettes[holo[0]-1];
    const int n = p.bands, cx = w/2, cy = h/2;
    int raw[Limit*Limit], lo = 1 << 30, hi = -(1 << 30), span = 1;
    for (int i = 0; i < w*h; ++i) {
        band[i] = -1;
        if (!member[i]) continue;
        const int dx = i%w - cx, dy = cy - i/w;
        const int v = p.pattern==0 ? dx+dy : p.pattern==1 ? dy : p.pattern==2 ? holoSqrt((dx*dx+dy*dy)*256) :
            p.pattern==3 ? holoTurn(dx,dy) : dx;
        raw[i] = v;
        if (v < lo) lo = v;
        if (v > hi) hi = v;
        if (dx > span) span = dx;
        if (-dx > span) span = -dx;
    }
    for (int i = 0; i < w*h; ++i) {
        if (!member[i]) continue;
        const int v = raw[i];
        int t = p.pattern==3 ? v : p.pattern==4 ? (v >= 0 ? 32768 + v*32767/span : 32768 - (-v)*32767/span) :
            hi > lo ? (v-lo)*65535/(hi-lo) : 0;
        if (holo[1]) {
            const int k = holo[1]*10;
            t += (int)(holoWarp(i%w,i/w,holo[2])*k/1000) - 32768*k/1000;
        }
        if (p.pattern == 3) t = ((t%65536 + 65536)%65536 + 32768/n) % 65536;
        else t = t < 0 ? 0 : t > 65535 ? 65535 : t;
        band[i] = (signed char)(t*n/65536);
    }
    return n;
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
