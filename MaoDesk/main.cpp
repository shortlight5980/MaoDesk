#include "desktop.hpp"
#include <winrt/base.h>

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int count=0; LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&count);
    std::vector<std::wstring> args(argv,argv+count);LocalFree(argv);
    bool automated=args.size()>2 && (args[1]==L"--check" || args[1]==L"--preview" || args[1]==L"--raw-audit");
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        Rig rig=Rig::load();
        if(automated) {
            fs::create_directories(args[2]);
            if(args[1]==L"--raw-audit") {
                Desktop desktop(rig,args[2]);return desktop.run(false);
            }
            return args[1]==L"--check"?selfCheck(rig,args[2]):makePreview(rig,args[2]);
        }
        bool tune=args.size()>1 && args[1]==L"--tune";
        HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\MaoDesk.Overlay.v1");
        if(mutex && GetLastError()==ERROR_ALREADY_EXISTS) {
            if(tune) if(auto h=FindWindowW(L"MaoDesk.Overlay.1",nullptr)) PostMessageW(h,WM_APP+3,0,0);
            CloseHandle(mutex);return 0;
        }
        Desktop desktop(rig);int result=desktop.run(tune);
        if(mutex) CloseHandle(mutex);
        return result;
    } catch (const std::exception& e) {
        if(automated) {std::ofstream(fs::path(args[2])/L"error.txt")<<e.what()<<"\n";return 2;}
        MessageBoxW(nullptr,L"桌宠启动失败。请确认桌面图形服务可用，且同目录的 rig_anchors.json 有效。",L"小猫映射桌宠",MB_OK|MB_ICONERROR);
        return 2;
    } catch (...) {
        if(automated) {std::ofstream(fs::path(args[2])/L"error.txt")<<"Windows Runtime failure\n";return 3;}
        MessageBoxW(nullptr,L"无法读取角色配置或初始化桌面，请检查同目录的角色锚点文件。",L"小猫映射桌宠",MB_OK|MB_ICONERROR);
        return 3;
    }
}
