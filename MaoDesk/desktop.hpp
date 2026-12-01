#pragma once
#include "art.hpp"
#include "measure.hpp"
#include "pet_menu.hpp"
#include <atomic>
#include <thread>
#include <shellapi.h>

class FrameClock {
public:
    explicit FrameClock(HWND target);
    ~FrameClock();
    void run(bool enabled);
    void consume() {queued=false;}
    void wake();
private:
    void loop();
    HWND window;
    HANDLE stop,playing;
    std::atomic_bool queued{false};
    std::thread thread;
};
class Desktop {
public:
    explicit Desktop(const Rig& rig,fs::path rawAudit={});
    ~Desktop();
    int run(bool tune);
    static LRESULT CALLBACK route(HWND,UINT,WPARAM,LPARAM);
private:
    LRESULT message(UINT,WPARAM,LPARAM);
    void raw(HRAWINPUT,double);
    void animate();
    void wake(bool immediate=false);
    void reset();
    void setRegistration(bool enable);
    void tray(bool first);
    void notify(const wchar_t* text);
    void menu(POINT screen,bool pet);
    void command(UINT id);
    void zoom(double scale);
    V monitorField(POINT screen);
    void placement();
    void remember();
    void moveMode(bool on);
    void updateInteraction();
    void openTuning();
    void exportStats();
    bool suspended() const {return paused||locked||moving;}
    V local(POINT p) const;
    Model model;
    Art art;
    Settings settings;
    Latency latency;
    HWND window=nullptr,tuning=nullptr;
    std::unique_ptr<FrameClock> frames;
    std::unique_ptr<PetMenuInput> petMenu;
    POINT pos{},cursor{},dragStart{},dragOrigin{};
    RECT pointerMonitor{};
    bool contextPress=false,menuOpen=false;
    bool paused=false,locked=false,moving=false,dragging=false,registered=false,hasCursor=false;
    std::array<bool,768> waitForRelease{};
    bool trayAdded=false;
    double sizeFactor=1;
    UINT shellRestart=0;
    fs::path auditDir;
    int auditMarker=0;
    unsigned auditPackets=0,auditTagged=0,auditMake=0,auditBreak=0;
    unsigned auditScan=0,auditVk=0;
    unsigned auditMouseReports=0,auditMouseMoves=0;
    V auditMouseMin{},auditMouseMax{};
    double auditHoldSince=-1,auditLastFrame=-1;
    std::vector<double> auditCadence;
};
int selfCheck(const Rig&,const fs::path& folder);
int makePreview(const Rig&,const fs::path& folder);
HWND tuningWindow(HWND owner,Model& model);
