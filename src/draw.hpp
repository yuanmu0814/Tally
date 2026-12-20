#pragma once
#include "model.hpp"
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

namespace lp {
using Microsoft::WRL::ComPtr;
using Color=unsigned;
constexpr Color white=0xffffff,navy=0x202126;
// The desktop and the offscreen exporter share one render thread and color scheme.
inline bool dark=false,increasedContrast=false;
inline Color ink,muted,subtle,line,paper,bg,blue,teal,violet,orange,red,ice,primary,
    rail,selection,grouped,track,raised,plotBlue,plotViolet;
inline std::array<Color,7> palette;
inline void appearance(bool night,bool high=false) {
    dark=night;increasedContrast=high;
    paper=dark?0x1c1c1e:white;
    bg=paper;
    ink=dark?0xf5f5f7:0x1d1d1f;
    muted=dark?0xb0b0b9:0x62626a;
    subtle=dark?0xa2a2ab:0x6c6c75;
    blue=dark?0x65afff:0x0062c7;
    primary=0x0066cc;
    teal=dark?0x61dbbf:0x007568;
    violet=dark?0xbe98ff:0x7544cc;
    orange=dark?0xffb249:0xb45309;
    red=dark?0xff8a87:0xc33336;
    line=dark?0x38383c:0xe4e4e8;
    rail=dark?0x242426:0xf4f4f6;
    grouped=dark?0x27272a:0xf6f6f8;
    track=dark?0x333336:0xefeff2;
    raised=dark?0x57575c:white;
    selection=dark?0x293e5d:0xdfeafa;
    ice=dark?0x28374b:0xedf5ff;
    plotBlue=dark?0x55aeff:0x1574e9;
    plotViolet=dark?0xc097ff:0x8a50dc;
    if(high){
        ink=dark?white:0;muted=subtle=dark?0xe8e8e8:0x363636;
        line=dark?0x999999:0x7a7a7a;
        blue=dark?0x94d7ff:0x004996;
    }
    palette={plotBlue,plotViolet,dark?0x45d7bfu:0x008673u,dark?0xffab58u:0xc26914u,
             dark?0xf88ca4u:0xc9406bu,0x718094,0x6372bc};
}
inline Color bestInk(Color c){
    auto f=[](Color n){double s=(n&255)/255.;return s<.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
    double lum=.2126*f(c>>16)+.7152*f(c>>8)+.0722*f(c);
    return lum>.179?0x000000:white;
}
inline Color mix(Color a,Color b,double t) {
    t=std::clamp(t,0.,1.);
    Color out=0;
    for(int i:{0,8,16})out|=Color(std::round(((a>>i)&255)*(1-t)+((b>>i)&255)*t))<<i;
    return out;
}
inline Color heatColor(double t) {
    const Color stops[]={dark?0x363942u:0xe9eff8u,0xbadfff,0x83ccff,0x49acfa,0x267ae8,0x4650d7,0x692cc4};
    t=std::clamp(t,0.,1.)*6;
    int k=std::min(5,int(t));
    return mix(stops[k],stops[k+1],t-k);
}
struct Box {
    float x=0,y=0,w=0,h=0;
    float right()const{return x+w;}
    float bottom()const{return y+h;}
    float cx()const{return x+w/2;}
    float cy()const{return y+h/2;}
    Box pad(float p)const{return {x+p,y+p,w-p*2,h-p*2};}
    bool has(float a,float b)const{return a>=x&&a<right()&&b>=y&&b<bottom();}
    D2D1_RECT_F rect()const{return D2D1::RectF(x,y,right(),bottom());}
};
enum Align {Start,Center,End};
enum Icon {Logo,Home,Kbd,Net,Clock,Settings,Archive,Mouse,ArrowDown,ArrowUp,Export,Chev,Next,Prev,
           Play,Pause,Monitor,Cpu,Memory,Gpu,Calendar,Folder,Check,Search,Trash,Refresh,Lock,ChartIcon,
           Bolt,AppsIcon,Wifi,Save,Filter,Info,Split,Wave,Panel,Ellipsis,Pin,ChevronUp,GridFile,Photo,Power,None};
inline void graphicsCheck(HRESULT hr) {
    if(FAILED(hr))throw std::runtime_error("Direct2D/WIC: "+std::to_string(unsigned(hr)));
}
struct Graphics {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> fonts;
    ComPtr<IWICImagingFactory> wic;
    ComPtr<ID2D1StrokeStyle> round;
    Str uiFace=L"Segoe UI",displayFace=L"Segoe UI",hanFace=L"Microsoft YaHei UI";
    map<std::tuple<int,int,Align,bool>,ComPtr<IDWriteTextFormat>> formats;
    void init(){
        graphicsCheck(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        graphicsCheck(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(fonts.GetAddressOf())));
        graphicsCheck(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
        ComPtr<IDWriteFontCollection> fontsInstalled;
        if(SUCCEEDED(fonts->GetSystemFontCollection(&fontsInstalled))){
            auto exists=[&](const wchar_t* family){
                UINT32 index=0;BOOL found=FALSE;
                return SUCCEEDED(fontsInstalled->FindFamilyName(family,&index,&found))&&found;
            };
            if(exists(L"Segoe UI Variable Text"))uiFace=L"Segoe UI Variable Text";
            if(exists(L"Segoe UI Variable Display"))displayFace=L"Segoe UI Variable Display";
            if(exists(L"Noto Sans SC"))hanFace=L"Noto Sans SC";
        }
        auto style=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,
                                             D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
        graphicsCheck(factory->CreateStrokeStyle(style,nullptr,0,&round));
    }
    IDWriteTextFormat* format(float size,int weight,Align align,bool han=false) {
        auto& f=formats[{int(size*10),weight,align,han}];
        if(!f) {
            graphicsCheck(fonts->CreateTextFormat((han?hanFace:size>=21?displayFace:uiFace).c_str(),nullptr,DWRITE_FONT_WEIGHT(weight),
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"zh-CN",&f));
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            f->SetTextAlignment(align==Start?DWRITE_TEXT_ALIGNMENT_LEADING:
                align==Center?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            ComPtr<IDWriteInlineObject> ellipsis;
            if(SUCCEEDED(fonts->CreateEllipsisTrimmingSign(f.Get(),&ellipsis)))f->SetTrimming(&trim,ellipsis.Get());
        }
        return f.Get();
    }
    void png(const Str& file,float w,float h,float scale,std::function<void(ID2D1RenderTarget*)> render) {
        UINT x=UINT(std::ceil(w*scale)),y=UINT(std::ceil(h*scale));
        ComPtr<IWICBitmap> bitmap;
        graphicsCheck(wic->CreateBitmap(x,y,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap));
        ComPtr<ID2D1RenderTarget> target;
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96*scale,96*scale);
        graphicsCheck(factory->CreateWicBitmapRenderTarget(bitmap.Get(),props,&target));
        target->BeginDraw();
        render(target.Get());
        graphicsCheck(target->EndDraw());
        ComPtr<IWICStream> stream;
        graphicsCheck(wic->CreateStream(&stream));
        graphicsCheck(stream->InitializeFromFilename(file.c_str(),GENERIC_WRITE));
        ComPtr<IWICBitmapEncoder> encoder;
        graphicsCheck(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
        graphicsCheck(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        ComPtr<IWICBitmapFrameEncode> frame;
        graphicsCheck(encoder->CreateNewFrame(&frame,nullptr));
        graphicsCheck(frame->Initialize(nullptr));
        graphicsCheck(frame->SetSize(x,y));
        WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;
        graphicsCheck(frame->SetPixelFormat(&fmt));
        graphicsCheck(frame->WriteSource(bitmap.Get(),nullptr));
        graphicsCheck(frame->Commit());
        graphicsCheck(encoder->Commit());
    }
};

class Canvas {
    ComPtr<ID2D1SolidColorBrush> brush;
public:
    Graphics& g;
    ID2D1RenderTarget* rt;
    Canvas(Graphics& engine,ID2D1RenderTarget* t):g(engine),rt(t) {
        graphicsCheck(t->CreateSolidColorBrush(D2D1::ColorF(0u),&brush));
        t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    ID2D1Brush* color(Color c,float opacity=1){
        brush->SetColor(D2D1::ColorF(c,opacity));return brush.Get();
    }
    void text(Box r,const Str& s,float size=14,Color c=ink,int weight=400,Align align=Start) {
        if(r.w<=0||r.h<=0||s.empty())return;
        bool han=std::any_of(s.begin(),s.end(),[](wchar_t ch){return ch>=0x3400&&ch<=0x9fff;});
        rt->DrawText(s.c_str(),UINT(s.size()),g.format(size,weight,align,han),r.rect(),color(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    float width(const Str& s,float size,int weight=400) {
        ComPtr<IDWriteTextLayout> layout;
        bool han=std::any_of(s.begin(),s.end(),[](wchar_t ch){return ch>=0x3400&&ch<=0x9fff;});
        graphicsCheck(g.fonts->CreateTextLayout(s.c_str(),UINT(s.size()),g.format(size,weight,Start,han),4096,120,&layout));
        DWRITE_TEXT_METRICS m{};layout->GetMetrics(&m);return m.widthIncludingTrailingWhitespace;
    }
    Str fitLabel(const Str& s,float room,float size,int weight=400){
        if(s.size()*size<=room||width(s,size,weight)<=room)return s;
        size_t lo=0,hi=s.size();
        while(lo+1<hi){
            size_t mid=(lo+hi)/2;
            if(width(s.substr(0,mid)+L"…",size,weight)<=room)lo=mid;
            else hi=mid;
        }
        if(lo&&s[lo-1]>=0xd800&&s[lo-1]<=0xdbff)--lo;
        return s.substr(0,lo)+L"…";
    }
    ComPtr<ID2D1LinearGradientBrush> fade(D2D1_POINT_2F from,D2D1_POINT_2F to,Color a,Color b,
                                         float opacityA=1,float opacityB=1){
        D2D1_GRADIENT_STOP stops[2]={{0,D2D1::ColorF(a,opacityA)},{1,D2D1::ColorF(b,opacityB)}};
        ComPtr<ID2D1GradientStopCollection> collection;
        graphicsCheck(rt->CreateGradientStopCollection(stops,2,&collection));
        ComPtr<ID2D1LinearGradientBrush> result;
        graphicsCheck(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(from,to),collection.Get(),&result));
        return result;
    }
    void blend(Box b,Color top,Color bottom,float radius=0,bool diagonal=false){
        auto gradient=fade({b.x,b.y},{diagonal?b.right():b.x,b.bottom()},top,bottom);
        rt->FillRoundedRectangle(D2D1::RoundedRect(b.rect(),radius,radius),gradient.Get());
    }
    void fill(Box r,Color c,float radius=0,float opacity=1) {
        if(r.w<=0||r.h<=0)return;
        if(radius>0)rt->FillRoundedRectangle(D2D1::RoundedRect(r.rect(),radius,radius),color(c,opacity));
        else rt->FillRectangle(r.rect(),color(c,opacity));
    }
    void border(Box r,Color c,float radius=0,float weight=1) {
        rt->DrawRoundedRectangle(D2D1::RoundedRect(r.pad(weight*.5f).rect(),radius,radius),color(c),weight);
    }
    void dot(float x,float y,float radius,Color c,float opacity=1) {
        rt->FillEllipse(D2D1::Ellipse({x,y},radius,radius),color(c,opacity));
    }
    void ring(float x,float y,float radius,Color c,float weight=1.6f) {
        rt->DrawEllipse(D2D1::Ellipse({x,y},radius,radius),color(c),weight);
    }
    void rule(float x,float y,float a,float b,Color c=line,float weight=1) {
        rt->DrawLine({x,y},{a,b},color(c),weight,g.round.Get());
    }
    void path(const vector<D2D1_POINT_2F>& points,Color c,float weight=1.8f,bool closed=false,float opacity=1,ID2D1Brush* paint=nullptr) {
        if(points.size()<2)return;
        ComPtr<ID2D1PathGeometry> geo;
        ComPtr<ID2D1GeometrySink> sink;
        graphicsCheck(g.factory->CreatePathGeometry(&geo));
        graphicsCheck(geo->Open(&sink));
        sink->BeginFigure(points.front(),closed?D2D1_FIGURE_BEGIN_FILLED:D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLines(points.data()+1,UINT(points.size()-1));
        sink->EndFigure(closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
        graphicsCheck(sink->Close());
        if(!paint)paint=color(c,opacity);
        if(closed)rt->FillGeometry(geo.Get(),paint);
        else rt->DrawGeometry(geo.Get(),paint,weight,g.round.Get());
    }
    void card(Box r,float radius=16) {
        fill(r,grouped,radius);
        if(increasedContrast)border(r,line,radius);
    }
    void lift(Box r,float radius) {
        fill({r.x-1,r.y,r.w+2,r.h+2},0x000000,radius+1,dark?.16f:.035f);
        fill({r.x,r.y+1,r.w,r.h},0x000000,radius,dark?.21f:.075f);
        fill(r,raised,radius);
    }
    void icon(Icon type,float x,float y,float size,Color c) {
        float s=size/24,t=std::max(1.25f,1.8f*s);
        auto pt=[&](float a,float b){return D2D1::Point2F(x+a*s,y+b*s);};
        auto draw=[&](std::initializer_list<float> p,bool closed=false){
            vector<D2D1_POINT_2F> pts;
            for(auto it=p.begin();it!=p.end();it+=2)pts.push_back(pt(*it,*(it+1)));
            path(pts,c,t,closed);
        };
        auto rect=[&](float a,float b,float w,float h,float r=2,bool solid=false){
            Box q{x+a*s,y+b*s,w*s,h*s};
            if(solid)fill(q,c,r*s);else border(q,c,r*s,t);
        };
        auto cir=[&](float a,float b,float r){ring(x+a*s,y+b*s,r*s,c,t);};
        switch(type){
        case Split:rect(1.5f,3,21,18,4);draw({9,4,9,20});draw({5,8,6,8});draw({5,12,6,12});break;
        case Wave:draw({3,10,3,14});draw({7.5f,6,7.5f,18});draw({12,2,12,22});draw({16.5f,8,16.5f,16});draw({21,10,21,14});break;
        case Panel:rect(2,3,9,8,2);rect(13,3,9,8,2);rect(2,13,9,8,2);rect(13,13,9,8,2);break;
        case Ellipsis:for(int i:{6,12,18})dot(x+i*s,y+12*s,1.6f*s,c);break;
        case Pin:draw({9,3,20,14,17,14,12,16,8,13,4,11,8,8,9,3});draw({9,15,3,21});break;
        case Logo:draw({2,13,6,13,9,5,13.5f,19,17,10,19,13,22,13});break;
        case Home:draw({3,10,12,2,21,10,21,21,15,21,15,14,9,14,9,21,3,21,3,10});break;
        case Kbd:
            rect(1,4,22,16,3);
            for(int i=0;i<2;++i)for(int j=0;j<5;++j)dot(x+(5+j*3.5f)*s,y+(8.5f+i*3.5f)*s,1.05f*s,c);
            draw({8,16,16,16});break;
        case Net:rect(8,1,8,7);rect(1,16,8,7);rect(15,16,8,7);draw({12,8,12,12,5,12,5,16});draw({12,12,19,12,19,16});break;
        case Clock:cir(12,12,9.6f);draw({12,6,12,12,16,14});break;
        case Settings:
            cir(12,12,7.8f);cir(12,12,3);
            for(int i=0;i<8;++i){float a=i*.785398f;draw({12+8*std::cos(a),12+8*std::sin(a),12+10.5f*std::cos(a),12+10.5f*std::sin(a)});}
            break;
        case Archive:rect(2,3,20,6);rect(4,8,16,13);draw({10,13,14,13});break;
        case Mouse:rect(4,1,16,22,8);draw({12,6,12,10});break;
        case ArrowDown:draw({12,3,12,21});draw({5,14,12,21,19,14});break;
        case ArrowUp:draw({12,3,12,21});draw({5,10,12,3,19,10});break;
        case Export:draw({3,15,3,20,21,20,21,15});draw({12,3,12,15});draw({7,10,12,15,17,10});break;
        case Chev:draw({6,9,12,15,18,9});break;
        case ChevronUp:draw({6,15,12,9,18,15});break;
        case GridFile:rect(2,3,20,18);draw({2,9,22,9});draw({2,15,22,15});draw({9,9,9,21});break;
        case Photo:rect(2,3,20,18,3);cir(8,9,2);draw({3,18,9,13,12,16,17,10,22,15});break;
        case Power:draw({12,2,12,11});draw({6,5,3,9,3,14,6,19,10,21,14,21,18,19,21,14,21,9,18,5});break;
        case Prev:draw({15,5,8,12,15,19});break;
        case Next:draw({9,5,16,12,9,19});break;
        case Play:draw({6,3,21,12,6,21},true);break;
        case Pause:rect(6,4,4,16,1,true);rect(14,4,4,16,1,true);break;
        case Monitor:rect(1,2,22,15,3);draw({12,17,12,21});draw({7,21,17,21});break;
        case Cpu:rect(5,5,14,14);rect(9,9,6,6,1);
            for(float i:{8.f,12.f,16.f}){draw({i,2,i,5});draw({i,19,i,22});draw({2,i,5,i});draw({19,i,22,i});}break;
        case Memory:rect(1,5,22,13);for(float i:{5.f,9.5f,14.f,18.5f}){draw({i,10,i,13});draw({i,18,i,20});}break;
        case Gpu:rect(1,4,22,15);cir(8,11,3.5f);draw({15,9,19,9});draw({15,13,19,13});break;
        case Calendar:rect(2,4,20,18,3);draw({3,10,21,10});draw({7,2,7,6});draw({17,2,17,6});break;
        case Folder:draw({2,5,9,5,12,8,22,8,22,20,2,20,2,5});break;
        case Check:draw({4,12,10,18,21,6});break;
        case Search:cir(10,10,7);draw({15,15,21,21});break;
        case Trash:draw({3,6,21,6});draw({9,6,9,3,15,3,15,6});draw({6,6,7,21,17,21,18,6});draw({10,10,10,17});draw({14,10,14,17});break;
        case Refresh:draw({3,11,5,6,10,3,15,4,20,8});draw({20,3,20,8,15,8});draw({21,13,19,18,14,21,9,20,4,16});draw({4,21,4,16,9,16});break;
        case Lock:rect(4,10,16,12);draw({7,10,7,6,9,3,15,3,17,6,17,10});draw({12,15,12,17});break;
        case ChartIcon:draw({3,3,3,21,22,21});draw({7,16,7,12});draw({13,16,13,5});draw({19,16,19,9});break;
        case Bolt:draw({14,2,4,14,11,14,10,22,20,10,13,10,14,2});break;
        case AppsIcon:for(float a:{2.f,13.f})for(float b:{2.f,13.f})rect(a,b,9,9);break;
        case Wifi:draw({2,8,7,5,12,4,17,5,22,8});draw({6,12,9,10,15,10,18,12});cir(12,17,1.5f);break;
        case Save:rect(3,3,18,18,3);rect(7,12,10,9);draw({8,3,8,8,16,8,16,3});break;
        case Filter:draw({2,4,22,4,15,12,15,19,9,22,9,12,2,4});break;
        case Info:cir(12,12,9);draw({12,11,12,17});dot(x+12*s,y+7*s,s,c);break;
        default:break;
        }
    }
};
} // namespace lp
