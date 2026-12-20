#pragma once
#include "dropdown.hpp"
#include <windowsx.h>

namespace lp {
// The main window can be hidden or minimized. Host the same menu renderer
// in a small independent tool window on the taskbar's monitor.
constexpr UINT trayChoice=WM_APP+28;
class TrayPopup {
    Dropdown menu;
    HWND owner=nullptr,hwnd=nullptr;
    int pendingChoice=-1;
    Graphics* engine=nullptr;
    float scale=1;
    ComPtr<ID2D1HwndRenderTarget> target;
    void paint(){
        if(!target){
            RECT r{};GetClientRect(hwnd,&r);
            auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE);
            auto windowProps=D2D1::HwndRenderTargetProperties(hwnd,D2D1::SizeU(r.right,r.bottom));
            graphicsCheck(engine->factory->CreateHwndRenderTarget(props,windowProps,&target));
            target->SetDpi(96*scale,96*scale);
        }
        target->BeginDraw();
        target->Clear(D2D1::ColorF(dark?0x2c2c2eu:white));
        Canvas c(*engine,target.Get());
        menu.draw(c,false);
        auto hr=target->EndDraw();
        if(hr==D2DERR_RECREATE_TARGET){target.Reset();InvalidateRect(hwnd,nullptr,FALSE);}
        else graphicsCheck(hr);
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
        auto self=reinterpret_cast<TrayPopup*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<TrayPopup*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->hwnd=h;
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(!self)return DefWindowProcW(h,msg,wp,lp);
        try{return self->onEvent(h,msg,wp,lp);}
        catch(...){PostMessageW(h,WM_CLOSE,0,0);return 0;}
    }
    LRESULT onEvent(HWND h,UINT msg,WPARAM wp,LPARAM lp){
        switch(msg){
        case WM_NCDESTROY:
            SetWindowLongPtrW(h,GWLP_USERDATA,0);target.Reset();hwnd=nullptr;
            break;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;BeginPaint(h,&ps);
            try{paint();}catch(...){EndPaint(h,&ps);throw;}
            EndPaint(h,&ps);return 0;
        }
        case WM_ACTIVATE:
            if(LOWORD(wp)==WA_INACTIVE)PostMessageW(h,WM_CLOSE,0,0);
            break;
        case WM_DISPLAYCHANGE:case WM_DPICHANGED:case WM_CANCELMODE:case WM_SETTINGCHANGE:
            PostMessageW(h,WM_CLOSE,0,0);return 0;
        case WM_MOUSEMOVE:{
            menu.point(GET_X_LPARAM(lp)/scale,GET_Y_LPARAM(lp)/scale);
            TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,h,0};TrackMouseEvent(&leave);
            InvalidateRect(h,nullptr,FALSE);return 0;
        }
        case WM_MOUSELEAVE:menu.point(-1,-1);InvalidateRect(h,nullptr,FALSE);return 0;
        case WM_LBUTTONUP:case WM_RBUTTONUP:case WM_KEYDOWN:
            if(msg==WM_KEYDOWN)menu.key(unsigned(wp));
            else menu.release(GET_X_LPARAM(lp)/scale,GET_Y_LPARAM(lp)/scale);
            if(menu.result!=Dropdown::pending){
                int choice=menu.result;
                DestroyWindow(h);
                if(choice>=0){pendingChoice=choice;PostMessageW(owner,trayChoice,0,0);}
            }else InvalidateRect(h,nullptr,FALSE);
            return 0;
        }
        return DefWindowProcW(h,msg,wp,lp);
    }
public:
    int takeChoice(){int choice=pendingChoice;pendingChoice=-1;return choice;}
    void close(){if(hwnd)DestroyWindow(hwnd);}
    ~TrayPopup(){close();}
    void show(HWND parent,Graphics& graphics,bool active){
        close();owner=parent;engine=&graphics;
        WNDCLASSW wc{};
        wc.style=CS_DROPSHADOW;wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"Tally.TrayMenu";wc.lpfnWndProc=proc;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
            throw std::runtime_error("Tray menu class unavailable");
        menu.begin(TrayMenu,{L"打开 "+Str(productName),active?L"暂停统计":L"开始统计",L"保存本地快照",L"退出"},-1,{},0,0);
        menu.paused=!active;
        POINT pt{};GetCursorPos(&pt);
        MONITORINFO mon{};mon.cbSize=sizeof(mon);
        GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mon);
        if(!CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,productName,WS_POPUP,
            pt.x,pt.y,1,1,nullptr,nullptr,wc.hInstance,this))throw std::runtime_error("Tray menu unavailable");
        scale=GetDpiForWindow(hwnd)/96.f;
        LONG w=LONG(std::ceil(menu.box.w*scale)),h=LONG(std::ceil(menu.box.h*scale));
        LONG gap=LONG(std::ceil(7*scale)),diameter=LONG(std::ceil(30*scale));
        auto r=mon.rcWork;
        LONG x=std::clamp(pt.x-w/2,r.left+gap,std::max(r.left+gap,r.right-w-gap));
        LONG y=std::clamp(pt.y-h-gap,r.top+gap,std::max(r.top+gap,r.bottom-h-gap));
        SetWindowPos(hwnd,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE);
        auto mask=CreateRoundRectRgn(0,0,w+1,h+1,diameter,diameter);
        if(mask&&!SetWindowRgn(hwnd,mask,FALSE))DeleteObject(mask);
#ifdef LP_SMOKE
        paint();
        SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
        if(menu.hot!=0)throw std::runtime_error("Tray selection failed");
        SendMessageW(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
        if(hwnd)throw std::runtime_error("Tray dismissal failed");
#else
        ShowWindow(hwnd,SW_SHOWNORMAL);SetForegroundWindow(hwnd);UpdateWindow(hwnd);
#endif
    }
};
} // namespace lp
