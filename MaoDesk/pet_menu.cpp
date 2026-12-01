#include "pet_menu.hpp"

thread_local PetMenuInput* PetMenuInput::active=nullptr;

PetMenuInput::PetMenuInput(HWND owner):window(owner),ready(CreateEventW(nullptr,TRUE,FALSE,nullptr)) {
    if(!ready) throw std::runtime_error("Could not initialize the pet menu");
    worker=std::thread([this]{loop();});
    WaitForSingleObject(ready,INFINITE);
}
PetMenuInput::~PetMenuInput() {
    PostThreadMessageW(threadId,WM_QUIT,0,0);
    worker.join();CloseHandle(ready);
}
bool PetMenuInput::Pose::hit(POINT p) const {
    return PtInRect(&screen,p) && cat.contains({(p.x-screen.left)/scale,(p.y-screen.top)/scale});
}
void PetMenuInput::publish(const CatOutline& outline,POINT origin,double scale,V size) {
    RECT rect={origin.x,origin.y,origin.x+LONG(std::lround(size.x*scale)),origin.y+LONG(std::lround(size.y*scale))};
    std::shared_ptr<const Pose> next=std::make_shared<Pose>(Pose{outline,rect,scale});
    std::atomic_store(&pose,std::move(next));
}
void PetMenuInput::loop() {
    MSG msg{};PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE);
    threadId=GetCurrentThreadId();active=this;
    HHOOK hook=SetWindowsHookExW(WH_MOUSE_LL,filter,GetModuleHandleW(nullptr),0);
    installed=hook!=nullptr;SetEvent(ready);
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(hook) UnhookWindowsHookEx(hook);
    active=nullptr;
}
LRESULT CALLBACK PetMenuInput::filter(int code,WPARAM msg,LPARAM data) {
    if(code==HC_ACTION && (msg==WM_RBUTTONDOWN || msg==WM_RBUTTONUP) && active &&
       active->handle(msg,reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt)) return 1;
    return CallNextHookEx(nullptr,code,msg,data);
}
bool PetMenuInput::handle(WPARAM msg,POINT p) {
    if(msg==WM_RBUTTONUP && !armed) return false;
    bool paired=armed;armed=false;
    if(!enabled.load(std::memory_order_relaxed)) return paired;
    auto frame=std::atomic_load(&pose);
    bool inside=frame && frame->hit(p);
    if(msg==WM_RBUTTONUP){
        if(inside) PostMessageW(window,Open,WPARAM(p.x),LPARAM(p.y));
        return true;
    }
    if(!inside) return false;
    GUITHREADINFO gui{sizeof(gui)};
    if(GetGUIThreadInfo(0,&gui) && (gui.hwndCapture || (gui.flags&(GUI_INMENUMODE|GUI_POPUPMENUMODE|GUI_INMOVESIZE)))) return false;
    // A different topmost window (for example the taskbar) can cover the pet.
    HWND below=GetAncestor(WindowFromPoint(p),GA_ROOT);
    for(HWND above=GetWindow(window,GW_HWNDPREV);above;above=GetWindow(above,GW_HWNDPREV)){
        if(above==below) return false;
    }
    armed=true;return true;
}
