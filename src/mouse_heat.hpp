#pragma once
#include "draw.hpp"

namespace lp {
// The field and its legend use the same ramp in both Windows themes.
struct MouseHeat {
    struct Stop {float at; Color rgb;};
    static constexpr Stop stops[]={
        {0.f,0x7678f6},{.24f,0x76f5f6},{.48f,0x76f575},{.59f,0xb2f65e},
        {.69f,0xf6f551},{.82f,0xfa8935},{.92f,0xfc411e},{1.f,0xfe0806}
    };
    static Color color(float t){
        for(size_t i=1;i<std::size(stops);++i){
            auto a=stops[i-1],b=stops[i];
            if(t<=b.at)return mix(a.rgb,b.rgb,(t-a.at)/(b.at-a.at));
        }
        return stops[std::size(stops)-1].rgb;
    }

    static constexpr int samples=3,width=gridW*samples,height=gridH*samples;
    map<int,i64> counts;
    vector<uint32_t> pixels;
    ComPtr<ID2D1RenderTarget> surface;
    ComPtr<ID2D1Bitmap> texture;
    void releaseGraphics(){texture.Reset();surface.Reset();}
    static void smoothGrid(vector<float>& density,const map<int,i64>& grid){
        if(grid.empty())return;
        static const auto weight=[]{
            constexpr float sigma=1.75f*samples;
            int halo=int(std::ceil(3.5f*sigma));
            vector<float> kernel(2*halo+samples);
            float sum=0;
            for(int j=0;j<int(kernel.size());++j){
                float d=(j-halo-(samples-1)*.5f)/sigma;
                kernel[j]=std::exp(-.5f*d*d);
                sum+=kernel[j];
            }
            for(float& v:kernel)v/=sum;
            return kernel;
        }();
        int halo=(int(weight.size())-samples)/2;
        // Separable convolution: only occupied cells feed the horizontal
        // pass, and each populated row is spread vertically just once.
        vector<float> lines(gridH*width);
        for(auto [i,n]:grid){
            if(i<0||i>=gridW*gridH||n<=0)continue;
            float* line=lines.data()+(i/gridW)*width;
            int x0=(i%gridW)*samples-halo;
            int end=std::min(width,x0+int(weight.size()));
            for(int x=std::max(0,x0);x<end;++x)line[x]+=float(n)*weight[x-x0];
        }
        for(int row=0;row<gridH;++row){
            const float* line=lines.data()+row*width;
            int left=0,right=width;
            while(left<right&&!line[left])++left;
            if(left==right)continue;
            while(!line[right-1])--right;
            int y0=row*samples-halo;
            int end=std::min(height,y0+int(weight.size()));
            for(int y=std::max(0,y0);y<end;++y){
                float* dst=density.data()+y*width;
                float v=weight[y-y0];
                for(int x=left;x<right;++x)dst[x]+=line[x]*v;
            }
        }
    }
    const vector<uint32_t>& image(const map<int,i64>& grid){
        if(!pixels.empty()&&counts==grid)return pixels;
        vector<float> density(width*height);
        smoothGrid(density,grid);
        float peak=*std::max_element(density.begin(),density.end());
        // Normalize before the log so a longer date range does not wash out
        // the cool background just because the number of clicks increased.
        static const auto ramp=[]{
            std::array<uint32_t,4097> colors{};
            for(size_t i=0;i<colors.size();++i){
                float t=std::log1p(6.f*i/(colors.size()-1))/std::log(7.f);
                colors[i]=0xff000000u|color(t);
            }
            return colors;
        }();
        texture.Reset();
        counts=grid;
        pixels.resize(density.size());
        float scale=peak>0?float(ramp.size()-1)/peak:0;
        for(size_t i=0;i<pixels.size();++i)pixels[i]=ramp[size_t(density[i]*scale+.5f)];
        return pixels;
    }
    void draw(Canvas& c,Box box,const View& v,bool exporting){
        auto& data=image(v.heat);
        if(!exporting&&surface.Get()!=c.rt){releaseGraphics();surface=c.rt;}
        ComPtr<ID2D1Bitmap> temporary;
        auto& bmp=exporting?temporary:texture;
        if(!bmp){
            auto props=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));
            graphicsCheck(c.rt->CreateBitmap(D2D1::SizeU(width,height),data.data(),4*width,props,&bmp));
        }
        c.rt->DrawBitmap(bmp.Get(),box.rect());
    }
    static Str readout(const View& v,Box box,float x,float y){
        auto it=v.heat.find(gridCell(x-box.x,y-box.y,box.w,box.h));
        return number(it==v.heat.end()?0:it->second)+L" 次点击";
    }
    static void legend(Canvas& c,Box bar){
        D2D1_GRADIENT_STOP colors[std::size(stops)];
        for(size_t i=0;i<std::size(stops);++i)colors[i]={stops[i].at,D2D1::ColorF(stops[i].rgb)};
        ComPtr<ID2D1GradientStopCollection> collection;
        graphicsCheck(c.rt->CreateGradientStopCollection(colors,UINT(std::size(stops)),&collection));
        ComPtr<ID2D1LinearGradientBrush> brush;
        graphicsCheck(c.rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(
            {bar.x,bar.y},{bar.right(),bar.y}),collection.Get(),&brush));
        c.rt->FillRoundedRectangle(D2D1::RoundedRect(bar.rect(),bar.h/2,bar.h/2),brush.Get());
        c.text({bar.x-27,bar.cy()-11,19,22},L"少",12.5f,muted,400,End);
        c.text({bar.right()+8,bar.cy()-11,19,22},L"多",12.5f,muted);
    }
};
} // namespace lp
