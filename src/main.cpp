#include "app.hpp"
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR command,int) {
    using namespace lp;
    if(command&&Str(command).starts_with(L"--tally-login-")){
        if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
        int code=login::helper(command);
        CoUninitialize();
        return code;
    }
    // Share the process lock with earlier releases to avoid double counting.
    HANDLE singleton=CreateMutexW(nullptr,FALSE,L"Local\\LocalPulse.Window.1");
    if(singleton&&GetLastError()==ERROR_ALREADY_EXISTS){
        auto h=FindWindowW(className,nullptr);
        if(h){ShowWindowAsync(h,SW_RESTORE);SetForegroundWindow(h);}
        CloseHandle(singleton);return 0;
    }
    int exitCode=0;
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
    WSADATA wsa{};
    WSAStartup(MAKEWORD(2,2),&wsa);
    try{Application app;upgradeLogin();app.create(localFolder());exitCode=app.run();}
    catch(const std::exception& ex){error(nullptr,Str(productName)+L" 无法启动。\n"+wide(ex.what()));exitCode=1;}
    WSACleanup();CoUninitialize();
    if(singleton)CloseHandle(singleton);
    return exitCode;
}
