// Build the multi-size Windows icon from the same pulse glyph used in the header.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstdint>
#include <vector>
int main(){
    std::ofstream f("build/app.ico",std::ios::binary);
    auto put=[&](unsigned v,int n=4){while(n--){f.put(char(v));v>>=8;}};
    std::vector<int> sizes={16,24,32,48,64,128,256};
    put(0,2);put(1,2);put(sizes.size(),2);
    int offset=6+16*sizes.size();
    for(int w:sizes){
        int bytes=40+4*w*w+((w+31)/32*4)*w;
        put(w,1);put(w,1);put(0,2);put(1,2);put(32,2);put(bytes);put(offset);offset+=bytes;
    }
    for(int w:sizes){
        put(40);put(w);put(w*2);put(1,2);put(32,2);
        for(int i=0;i<6;++i)put(0);
        for(int j=w-1;j>=0;--j)for(int i=0;i<w;++i){
            int a=0,white=0;
            for(int yy=0;yy<4;++yy)for(int xx=0;xx<4;++xx){
                double x=24*(i+(xx+.5)/4)/w,y=24*(j+(yy+.5)/4)/w;
                if(std::hypot(std::max(0.,std::abs(x-12)-6),std::max(0.,std::abs(y-12)-6))>5.9)continue;
                ++a;
                constexpr double heights[]={7,15,24,12,6};
                for(int k=0;k<5;++k){
                    double dx=x-12-(k-2)*3.5;
                    double dy=std::max(0.,std::abs(y-12)-(heights[k]-3.1)/3.);
                    if(std::hypot(dx,dy)<1.04){++white;break;}
                }
            }
            double t=double(i+j+1)/(2*w);
            for(int v:{int(255-22*t),int(173-107*t),int(18+66*t)})put(a?((a-white)*v+white*255)/a:0,1);
            put(a*255/16,1);
        }
        for(int k=0;k<(w+31)/32*w;++k)put(0);
    }
    return !f;
}
