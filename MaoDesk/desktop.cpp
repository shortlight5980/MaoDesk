#include "desktop.hpp"
#include <dwmapi.h>
#include <wtsapi32.h>
#include <shellscalingapi.h>
#include <windowsx.h>

namespace {
constexpr UINT Frame=WM_APP+1, Tray=WM_APP+2, Tune=WM_APP+3;
constexpr UINT BlinkTimer=1;
enum Command {Pause=101,Badges,Move,Small,Medium,Large,DefaultPlace,Export,Exit,ZoomIn,ZoomOut,Mini};
struct Monitor {HMONITOR handle; MONITORINFOEXW info;};
BOOL CALLBACK addMonitor(HMONITOR h,HDC,LPRECT,LPARAM param) {
    MONITORINFOEXW info{};info.cbSize=sizeof(info);
    if(GetMonitorInfoW(h,&info)) reinterpret_cast<std::vector<Monitor>*>(param)->push_back({h,info});
    return TRUE;
}
std::vector<Monitor> monitors() {
    std::vector<Monitor> list;EnumDisplayMonitors(nullptr,nullptr,addMonitor,reinterpret_cast<LPARAM>(&list));return list;
}
NOTIFYICONDATAW iconData(HWND h) {
    NOTIFYICONDATAW ni{};ni.cbSize=sizeof(ni);ni.hWnd=h;ni.uID=1;return ni;
}
}
FrameClock::FrameClock(HWND h):window(h),stop(CreateEventW(nullptr,TRUE,FALSE,nullptr)),
    playing(CreateEventW(nullptr,TRUE,FALSE,nullptr)),thread([this]{loop();}) {}
FrameClock::~FrameClock() {
    SetEvent(stop);if(thread.joinable()) thread.join();CloseHandle(playing);CloseHandle(stop);
}
void FrameClock::run(bool enabled){if(enabled) SetEvent(playing);else ResetEvent(playing);}
void FrameClock::wake(){if(!queued.exchange(true)) PostMessageW(window,Frame,0,0);}
void FrameClock::loop() {
    HANDLE events[]={stop,playing};
    while(WaitForMultipleObjects(2,events,FALSE,INFINITE)==WAIT_OBJECT_0+1) {
        auto t=clockSeconds();auto hr=DwmFlush();
        if(FAILED(hr) || clockSeconds()-t<.0015) {
            if(WaitForSingleObject(stop,8)==WAIT_OBJECT_0) break;
        }
        if(WaitForSingleObject(playing,0)==WAIT_OBJECT_0) wake();
    }
}
Desktop::Desktop(const Rig& r,fs::path rawAudit):model(r),art(r),
    settings(Settings::read(rawAudit)),auditDir(std::move(rawAudit)){}
Desktop::~Desktop() {
    frames.reset();
    if(trayAdded) {auto ni=iconData(window);Shell_NotifyIconW(NIM_DELETE,&ni);}
}
int Desktop::run(bool tune) {
    WNDCLASSW wc{};wc.lpfnWndProc=route;wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=auditDir.empty()?L"MaoDesk.Overlay.1":L"MaoDesk.RawAudit.1";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(102));RegisterClassW(&wc);
    window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        wc.lpszClassName,L"小猫映射桌宠",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,this);
    if(!window) throw std::runtime_error("Could not create pet window");
    shellRestart=RegisterWindowMessageW(L"TaskbarCreated");
    placement(); model.reset(clockSeconds()); frames=std::make_unique<FrameClock>(window);
    petMenu=std::make_unique<PetMenuInput>(window);updateInteraction();
    setRegistration(true);WTSRegisterSessionNotification(window,NOTIFY_FOR_THIS_SESSION);
    if(auditDir.empty()){
        RegisterHotKey(window,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F12);
        tray(true);
    }
    animate();ShowWindow(window,SW_SHOWNOACTIVATE);
    if(tune) openTuning();
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return int(msg.wParam);
}
LRESULT CALLBACK Desktop::route(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto p=reinterpret_cast<Desktop*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(msg==WM_NCCREATE) {
        p=static_cast<Desktop*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        p->window=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));
    }
    return p?p->message(msg,w,l):DefWindowProcW(h,msg,w,l);
}
void Desktop::setRegistration(bool enable) {
    if(enable==registered) return;
    waitForRelease.fill(false);
    if(enable) {
        for(const auto& key:model.rig.keys) {
            UINT sc=(key.scan&0x100)?((key.scan&0xff)|0xe000):key.scan;
            auto vk=MapVirtualKeyW(sc,MAPVK_VSC_TO_VK_EX);
            waitForRelease[key.scan]=vk && (GetAsyncKeyState(vk)&0x8000);
        }
    }
    RAWINPUTDEVICE device[2]{};
    for(int i=0;i<2;i++) {
        device[i].usUsagePage=1;device[i].usUsage=i?6:2;
        device[i].dwFlags=enable?(RIDEV_INPUTSINK|RIDEV_DEVNOTIFY):RIDEV_REMOVE;
        device[i].hwndTarget=enable?window:nullptr;
    }
    if(!RegisterRawInputDevices(device,2,sizeof(device[0]))) {
        if(enable) throw std::runtime_error("Raw Input registration failed");
        return;
    }
    registered=enable;
}
V Desktop::local(POINT p) const {return {(p.x-pos.x)/sizeFactor,(p.y-pos.y)/sizeFactor};}
V Desktop::monitorField(POINT screen) {
    if(!PtInRect(&pointerMonitor,screen)) {
        MONITORINFO info{sizeof(info)};
        if(!GetMonitorInfoW(MonitorFromPoint(screen,MONITOR_DEFAULTTONEAREST),&info)) return {};
        pointerMonitor=info.rcMonitor;
    }
    return {2.*(screen.x-pointerMonitor.left)/std::max(1L,pointerMonitor.right-pointerMonitor.left-1)-1.,
            2.*(screen.y-pointerMonitor.top)/std::max(1L,pointerMonitor.bottom-pointerMonitor.top-1)-1.};
}
void Desktop::raw(HRAWINPUT input,double received) {
    if(suspended()) return;
    RAWINPUT packet{}; UINT size=sizeof(packet);
    if(GetRawInputData(input,RID_INPUT,&packet,&size,sizeof(RAWINPUTHEADER))==UINT(-1)) return;
    if(packet.header.dwType==RIM_TYPEKEYBOARD) {
        const auto& k=packet.data.keyboard;
        if(!auditDir.empty()) {
            if(k.VKey!='F' && k.VKey!='J' && k.VKey!=VK_ESCAPE && k.VKey!=VK_RETURN) return;
            wchar_t activeClass[64]{};
            GetClassNameW(GetForegroundWindow(),activeClass,64);
            if(wcscmp(activeClass,L"MaoDeskOwnedInputTest")!=0) return;
            if(k.Flags&RI_KEY_BREAK) ++auditBreak;else ++auditMake;
            auditScan=k.MakeCode;auditVk=k.VKey;
            ++auditPackets;if(k.ExtraInformation==0x4d414f31) ++auditTagged;
        }
        if(!k.MakeCode || (k.Flags&RI_KEY_E1) || k.VKey==255) return;
        auto scan=k.MakeCode|((k.Flags&RI_KEY_E0)?0x100:0);
        bool down=(k.Flags&RI_KEY_BREAK)==0;
        if(scan<waitForRelease.size() && waitForRelease[scan]) {
            if(!down) waitForRelease[scan]=false;
            return;
        }
        if(model.onKey(scan,down,received)) {
            if(down) {
                latency.received(received);
                if(!auditDir.empty()) {auditMarker^=1;auditHoldSince=received;auditLastFrame=-1;}
            }
            if(!down && !auditDir.empty()) auditHoldSince=-1;
            model.step(received);wake(true);
        }
    } else if(packet.header.dwType==RIM_TYPEMOUSE) {
        if(!auditDir.empty()) {
            wchar_t cls[64]{};
            GetClassNameW(GetForegroundWindow(),cls,64);
            if(wcscmp(cls,L"MaoDeskOwnedInputTest")!=0) return;
            ++auditMouseReports;
        }
        const auto& m=packet.data.mouse;POINT p;
        if(!GetCursorPos(&p)) return;
        bool absolute=(m.usFlags&MOUSE_MOVE_ABSOLUTE)!=0;
        V delta=absolute?(hasCursor?V{double(p.x-cursor.x),double(p.y-cursor.y)}:V{}):
            V{double(m.lLastX),double(m.lLastY)};
        bool moved=delta.x!=0 || delta.y!=0 || (absolute && !hasCursor);
        if(moved && !auditDir.empty()) ++auditMouseMoves;
        int down=0,up=0;
        static const USHORT flags[][2]={{RI_MOUSE_LEFT_BUTTON_DOWN,RI_MOUSE_LEFT_BUTTON_UP},
            {RI_MOUSE_RIGHT_BUTTON_DOWN,RI_MOUSE_RIGHT_BUTTON_UP},{RI_MOUSE_MIDDLE_BUTTON_DOWN,RI_MOUSE_MIDDLE_BUTTON_UP},
            {RI_MOUSE_BUTTON_4_DOWN,RI_MOUSE_BUTTON_4_UP},{RI_MOUSE_BUTTON_5_DOWN,RI_MOUSE_BUTTON_5_UP}};
        for(int i=0;i<5;i++){
            if(m.usButtonFlags&flags[i][0]) down|=1<<i;
            if(m.usButtonFlags&flags[i][1]) up|=1<<i;
        }
        cursor=p;hasCursor=true;
        if(moved || down || up){
            bool idle=!model.active(received);
            model.onPointer(local(p),moved,down,up,received,PointerMotion{delta,monitorField(p)});wake(idle || down || up);
        }
    }
}
void Desktop::wake(bool immediate) {
    if(frames) {KillTimer(window,BlinkTimer);frames->run(true);if(immediate) frames->wake();}
}
void Desktop::animate() {
    if(!frames) return;
    frames->consume(); double now=clockSeconds();
    if(!suspended()) model.step(now);
    if(!auditDir.empty()){
        auditMouseMin={std::min(auditMouseMin.x,model.mouseOffset.x),std::min(auditMouseMin.y,model.mouseOffset.y)};
        auditMouseMax={std::max(auditMouseMax.x,model.mouseOffset.x),std::max(auditMouseMax.y,model.mouseOffset.y)};
    }
    art.draw(model,now,settings.badges,moving,auditDir.empty()?-1:auditMarker);
    if(art.present(window,pos)) {
        double submitted=clockSeconds();
        latency.submitted(submitted);
        if(petMenu && !moving && !locked) petMenu->publish(art.catOutline(),pos,sizeFactor,model.rig.size);
        if(!auditDir.empty() && auditHoldSince>=0 && submitted-auditHoldSince>.14) {
            if(auditLastFrame>0 && auditCadence.size()<2048) auditCadence.push_back((submitted-auditLastFrame)*1000.);
            auditLastFrame=submitted;
        }
    }
    if(suspended() || !model.active(now)) {
        frames->run(false);KillTimer(window,BlinkTimer);
        if(!suspended()) SetTimer(window,BlinkTimer,UINT(std::clamp((model.nextBlink-now)*1000.,16.,7000.)),nullptr);
    }
}
void Desktop::reset(){
    model.reset(clockSeconds());latency.clearPending();hasCursor=false;
    setRegistration(!suspended());updateInteraction();animate();
}
void Desktop::placement() {
    auto list=monitors();if(list.empty()) throw std::runtime_error("No desktop monitor");
    auto found=std::find_if(list.begin(),list.end(),[&](const Monitor& m){return settings.located && settings.display==m.info.szDevice;});
    if(found==list.end()) found=std::find_if(list.begin(),list.end(),[](const Monitor& m){return m.info.dwFlags&MONITORINFOF_PRIMARY;});
    if(found==list.end()) found=list.begin();
    UINT dpi=96,other=96;GetDpiForMonitor(found->handle,MDT_EFFECTIVE_DPI,&dpi,&other);
    double factor=settings.scale*dpi/96.;
    auto area=found->info.rcWork;int w=int(std::lround(model.rig.size.x*factor)),h=int(std::lround(model.rig.size.y*factor));
    sizeFactor=w/model.rig.size.x;art.resize(w,h);
    int availX=std::max(0,int(area.right-area.left)-w),availY=std::max(0,int(area.bottom-area.top)-h);
    pos.x=area.left+(settings.located?int(std::lround(availX*settings.x)):std::max(0,availX-int(22*factor)));
    pos.y=area.top+(settings.located?int(std::lround(availY*settings.y)):std::max(0,availY-int(12*factor)));
    SetWindowPos(window,HWND_TOPMOST,pos.x,pos.y,w,h,SWP_NOACTIVATE);
}
void Desktop::remember() {
    RECT box{pos.x,pos.y,pos.x+art.width,pos.y+art.height};
    MONITORINFOEXW info{};info.cbSize=sizeof(info);
    if(!GetMonitorInfoW(MonitorFromRect(&box,MONITOR_DEFAULTTONEAREST),&info)) return;
    auto a=info.rcWork;
    settings.x=unit(double(pos.x-a.left)/std::max(1L,a.right-a.left-art.width));
    settings.y=unit(double(pos.y-a.top)/std::max(1L,a.bottom-a.top-art.height));
    settings.display=info.szDevice;settings.located=true;settings.save(auditDir);
}
void Desktop::moveMode(bool on) {
    moving=on;dragging=false;
    reset();tray(false);
}
void Desktop::updateInteraction(){
    if(!petMenu) return;
    petMenu->enable(!moving && !locked && !menuOpen);
    bool through=!moving && petMenu->available();
    auto old=GetWindowLongPtrW(window,GWL_EXSTYLE);
    auto next=through?(old|WS_EX_TRANSPARENT):(old&~WS_EX_TRANSPARENT);
    if(old!=next) SetWindowLongPtrW(window,GWL_EXSTYLE,next);
}
void Desktop::tray(bool first) {
    auto ni=iconData(window);ni.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    ni.uCallbackMessage=Tray;ni.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(102));
    wcscpy_s(ni.szTip,paused?L"小猫映射桌宠 · 已暂停":moving?L"小猫映射桌宠 · 调整位置":L"小猫映射桌宠");
    if(Shell_NotifyIconW(first?NIM_ADD:NIM_MODIFY,&ni)) trayAdded=true;
}
void Desktop::notify(const wchar_t* message) {
    auto ni=iconData(window);ni.uFlags=NIF_INFO;ni.dwInfoFlags=NIIF_INFO;
    wcscpy_s(ni.szInfoTitle,L"小猫映射桌宠");wcsncpy_s(ni.szInfo,message,_TRUNCATE);Shell_NotifyIconW(NIM_MODIFY,&ni);
}
void Desktop::menu(POINT p,bool pet) {
    if(menuOpen || locked) return;
    HMENU popup=CreatePopupMenu();if(!popup) return;
    menuOpen=true;updateInteraction();
    auto item=[](HMENU m,UINT id,const wchar_t* name,bool checked=false){AppendMenuW(m,MF_STRING|(checked?MF_CHECKED:0),id,name);};
    if(pet){
        item(popup,ZoomIn,L"放大");item(popup,ZoomOut,L"缩小");
        if(settings.scale>=zoomStops.back()) EnableMenuItem(popup,ZoomIn,MF_BYCOMMAND|MF_GRAYED);
        if(settings.scale<=zoomStops.front()) EnableMenuItem(popup,ZoomOut,MF_BYCOMMAND|MF_GRAYED);
    }else{
        HMENU sizes=CreatePopupMenu();
        item(popup,Pause,L"暂停响应",paused);item(popup,Badges,L"显示键名",settings.badges);
        AppendMenuW(popup,MF_SEPARATOR,0,nullptr);item(popup,Move,L"调整位置",moving);
        item(sizes,Mini,L"迷你（50%）",settings.scale==zoomStops.front());
        item(sizes,Small,L"小（78%）",settings.scale==.78);item(sizes,Medium,L"标准（100%）",settings.scale==1.);
        item(sizes,Large,L"大（132%）",settings.scale==1.32);AppendMenuW(popup,MF_POPUP,UINT_PTR(sizes),L"大小");
        item(popup,DefaultPlace,L"回到屏幕右下角");item(popup,Export,L"导出延迟数据\tCtrl+Alt+F12");
    }
    AppendMenuW(popup,MF_SEPARATOR,0,nullptr);item(popup,Exit,L"退出");
    HWND previous=GetForegroundWindow();
    SetForegroundWindow(window);
    int id=TrackPopupMenuEx(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,window,nullptr);
    DestroyMenu(popup);menuOpen=false;updateInteraction();PostMessageW(window,WM_NULL,0,0);
    if(pet && GetForegroundWindow()==window && previous!=window && IsWindow(previous)) SetForegroundWindow(previous);
    if(id) command(id);
}
void Desktop::exportStats(){
    try {
        if(latency.values().empty()) {notify(L"响应过一次按键后即可导出数据。");return;}
        auto path=dataDirectory()/L"latency.csv";latency.exportCsv(path);
        notify(L"已导出到 %LOCALAPPDATA%\\MaoDesk\\latency.csv");
        ShellExecuteW(window,L"open",path.parent_path().c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    } catch(...) {notify(L"导出失败，请检查本地目录是否可写。");}
}
void Desktop::zoom(double scale) {
    if(scale==settings.scale) return;
    remember();settings.scale=scale;placement();settings.save(auditDir);
    animate();
}
void Desktop::command(UINT id) {
    switch(id){
    case Pause:paused=!paused;reset();tray(false);break;
    case Badges:settings.badges=!settings.badges;settings.save(auditDir);animate();break;
    case Move:moveMode(!moving);break;
    case Mini:zoom(zoomStops.front());break;
    case Small:case Medium:case Large:zoom(id==Small?.78:id==Large?1.32:1.);break;
    case ZoomIn:{
        auto next=std::upper_bound(zoomStops.begin(),zoomStops.end(),settings.scale+.0001);
        if(next!=zoomStops.end()) zoom(*next);
        break;}
    case ZoomOut:{
        auto at=std::lower_bound(zoomStops.begin(),zoomStops.end(),settings.scale-.0001);
        if(at!=zoomStops.begin()) zoom(*std::prev(at));
        break;}
    case DefaultPlace:settings.located=false;settings.save(auditDir);placement();reset();break;
    case Export:exportStats();break;
    case Exit:DestroyWindow(window);break;
    }
}
void Desktop::openTuning(){
    if(!IsWindow(tuning)) tuning=tuningWindow(window,model);
    ShowWindow(tuning,SW_SHOW);SetForegroundWindow(tuning);
}
LRESULT Desktop::message(UINT msg,WPARAM w,LPARAM l) {
    if(shellRestart && msg==shellRestart && auditDir.empty()){tray(true);return 0;}
    switch(msg){
    case WM_INPUT:raw(reinterpret_cast<HRAWINPUT>(l),clockSeconds());break;
    case WM_INPUT_DEVICE_CHANGE:if(w==GIDC_REMOVAL && frames) reset();return 0;
    case Frame:animate();return 0;
    case WM_TIMER:if(w==BlinkTimer){KillTimer(window,BlinkTimer);wake();}return 0;
    case Tray:if(l==WM_RBUTTONUP || l==WM_LBUTTONUP){POINT p;if(GetCursorPos(&p)) menu(p,false);}return 0;
    case WM_HOTKEY:if(w==1) exportStats();return 0;
    case Tune:openTuning();return 0;
    case PetMenuInput::Open:if(!locked && !moving) menu({LONG(w),LONG(l)},true);return 0;
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:{
        if(moving || contextPress) return HTCLIENT;
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
        return (!petMenu || !petMenu->available()) && art.catOutline().contains(local(p))?HTCLIENT:HTTRANSPARENT;}
    case WM_RBUTTONDOWN:{
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(window,&p);
        if(!menuOpen && art.catOutline().contains(local(p))){contextPress=true;SetCapture(window);}
        return 0;}
    case WM_RBUTTONUP:{
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(window,&p);
        bool show=contextPress && art.catOutline().contains(local(p));
        contextPress=false;if(GetCapture()==window) ReleaseCapture();
        if(show) menu(p,true);
        return 0;}
    case WM_SETCURSOR:if(moving){SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));return TRUE;}break;
    case WM_LBUTTONDOWN:if(moving){dragging=true;GetCursorPos(&dragStart);dragOrigin=pos;SetCapture(window);}return 0;
    case WM_MOUSEMOVE:if(moving && dragging){
        POINT p;GetCursorPos(&p);pos={dragOrigin.x+p.x-dragStart.x,dragOrigin.y+p.y-dragStart.y};
        SetWindowPos(window,HWND_TOPMOST,pos.x,pos.y,0,0,SWP_NOSIZE|SWP_NOACTIVATE);
    }return 0;
    case WM_LBUTTONUP:if(moving && dragging){dragging=false;ReleaseCapture();remember();placement();moveMode(false);}return 0;
    case WM_CAPTURECHANGED:dragging=contextPress=false;return 0;
    case WM_DISPLAYCHANGE:pointerMonitor={};if(frames && !dragging){placement();reset();}return 0;
    case WM_DPICHANGED:if(frames && !dragging){placement();reset();}return 0;
    case WM_WTSSESSION_CHANGE:
        if(w==WTS_SESSION_LOCK || w==WTS_CONSOLE_DISCONNECT || w==WTS_REMOTE_DISCONNECT){locked=true;reset();}
        if(w==WTS_SESSION_UNLOCK || w==WTS_CONSOLE_CONNECT || w==WTS_REMOTE_CONNECT){locked=false;reset();}
        return 0;
    case WM_DESTROY:{
        KillTimer(window,BlinkTimer);UnregisterHotKey(window,1);WTSUnRegisterSessionNotification(window);
        setRegistration(false);petMenu.reset();frames.reset();
        if(!auditDir.empty()) {
            latency.exportCsv(auditDir/L"raw-input-samples.csv");
            std::ofstream(auditDir/L"transport-counts.txt")<<auditPackets<<" raw test packets, "<<auditTagged<<" tagged, "
                <<auditMake<<" make, "<<auditBreak<<" break, last test scan/vk "<<auditScan<<"/"<<auditVk<<"\n";
            std::ofstream framesOut(auditDir/L"active-frame-intervals.csv");
            framesOut<<"active_frame_interval_ms\n";
            for(double interval:auditCadence) framesOut<<interval<<'\n';
            std::ofstream(auditDir/L"pointer-range.txt")<<"reports "<<auditMouseReports<<", moving "<<auditMouseMoves
                <<", range "<<auditMouseMin.x<<".."<<auditMouseMax.x<<" x "<<auditMouseMin.y<<".."<<auditMouseMax.y<<'\n';
        }
        auto ni=iconData(window);Shell_NotifyIconW(NIM_DELETE,&ni);trayAdded=false;
        PostQuitMessage(0);return 0;
    }}
    return DefWindowProcW(window,msg,w,l);
}
