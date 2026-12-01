#include "../native/preset.h"
#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
int main(int argc,char** argv) {
    assert(argc==2);
    std::ifstream f(argv[1]); std::string good((std::istreambuf_iterator<char>(f)),{});
    Preset p{}; assert(parsePreset(good.data(),good.size(),p));
    std::uint32_t seed=41777; auto next=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;};
    unsigned accepted=0;
    for(unsigned i=0;i<100000;++i) {
        std::string s=good;
        switch(i%4) {
            case 0:s.resize(next()%s.size());break;
            case 1:for(unsigned j=0;j<5;++j)s[next()%s.size()]=char(next());break;
            case 2:s.insert(next()%s.size(),next()%200,char(next()));break;
            case 3:s.assign(next()%12500,char(next()));break;
        }
        if(parsePreset(s.data(),s.size(),p)) {
            ++accepted; assert(p.w>=1&&p.w<=Limit&&p.h>=1&&p.h<=Limit);
            for(int j=0;j<p.w*p.h;++j)assert(p.mask[j]<=5);
        }
    }
    std::cout<<"100000 parser mutation cases; "<<accepted<<" valid variants; no sanitizer findings if run with ASan/UBSan.\n";
}
