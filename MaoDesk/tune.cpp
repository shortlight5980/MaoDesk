#include "desktop.hpp"
#include <commctrl.h>

namespace {
struct Knob {const wchar_t* label;int Timing::*field;int low,high;};
constexpr Knob knobs[]={
    {L"键爪伸出",&Timing::stroke,20,100},{L"键帽触键",&Timing::contact,15,100},
    {L"鼠标亮色",&Timing::mouseGlow,20,130},{L"伸向鼠标",&Timing::reach,50,240},
    {L"收爪",&Timing::release,35,180},{L"眼神跟随",&Timing::gaze,30,180},
    {L"摸头停留",&Timing::pet,50,300},{L"键鼠切换",&Timing::arbitration,80,380},
    {L"待机等待",&Timing::idle,250,1500},{L"坐姿归位",&Timing::settle,80,400}};
void update(HWND h,Model& model,int i) {
    int value=model.timing.*(knobs[i].field);
    SetWindowTextW(GetDlgItem(h,300+i),(std::to_wstring(value)+L" ms").c_str());
    SendMessageW(GetDlgItem(h,200+i),TBM_SETPOS,TRUE,value);
}
LRESULT CALLBACK panel(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto m=reinterpret_cast<Model*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(msg==WM_CREATE) {
        m=static_cast<Model*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(m));
        int dpi=GetDpiForWindow(h);
        auto px=[&](int n){return MulDiv(n,dpi,96);};
        auto font=reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        auto control=[&](const wchar_t* kind,const wchar_t* name,DWORD style,int x,int y,int width,int height,int id) {
            HWND child=CreateWindowExW(0,kind,name,WS_CHILD|WS_VISIBLE|style,px(x),px(y),px(width),px(height),h,
                reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return child;
        };
        for(int i=0;i<int(std::size(knobs));i++) {
            int y=12+i*36;
            control(L"STATIC",knobs[i].label,SS_CENTERIMAGE,14,y,65,26,100+i);
            auto track=control(TRACKBAR_CLASSW,L"",TBS_HORZ|TBS_NOTICKS,79,y,151,26,200+i);
            SendMessageW(track,TBM_SETRANGE,TRUE,MAKELPARAM(knobs[i].low,knobs[i].high));
            control(L"STATIC",L"",SS_RIGHT|SS_CENTERIMAGE,234,y,58,26,300+i);update(h,*m,i);
        }
        control(L"BUTTON",L"恢复默认",BS_PUSHBUTTON,207,379,85,28,10);
        return 0;
    }
    if(msg==WM_HSCROLL && m && l) {
        int i=GetDlgCtrlID(reinterpret_cast<HWND>(l))-200;
        if(i>=0 && i<int(std::size(knobs))) {
            m->timing.*(knobs[i].field)=int(SendMessageW(reinterpret_cast<HWND>(l),TBM_GETPOS,0,0));
            update(h,*m,i);
        }
        return 0;
    }
    if(msg==WM_COMMAND && LOWORD(w)==10 && m) {
        m->timing=Timing{};for(int i=0;i<int(std::size(knobs));i++) update(h,*m,i);return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
}
HWND tuningWindow(HWND owner,Model& model) {
    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_BAR_CLASSES};InitCommonControlsEx(&ic);
    WNDCLASSW wc{};wc.lpszClassName=L"MaoDesk.Tune";wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpfnWndProc=panel;wc.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    RegisterClassW(&wc);MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&mi);
    int dpi=GetDpiForWindow(owner);RECT r{0,0,MulDiv(310,dpi,96),MulDiv(421,dpi,96)};
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;
    AdjustWindowRectExForDpi(&r,style,FALSE,WS_EX_TOOLWINDOW,dpi);
    return CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"动效调校",style,mi.rcWork.right-(r.right-r.left)-20,
        mi.rcWork.top+20,r.right-r.left,r.bottom-r.top,owner,nullptr,wc.hInstance,&model);
}
