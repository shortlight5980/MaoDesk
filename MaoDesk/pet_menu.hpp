#pragma once
#include "platform.hpp"
#include "hit.hpp"
#include <atomic>
#include <memory>
#include <thread>

class PetMenuInput {
public:
    static constexpr UINT Open=WM_APP+4;
    explicit PetMenuInput(HWND owner);
    ~PetMenuInput();
    void publish(const CatOutline& outline,POINT origin,double scale,V size);
    void enable(bool on) {enabled.store(on,std::memory_order_relaxed);}
    bool available() const {return installed;}
private:
    struct Pose {
        CatOutline cat;
        RECT screen;
        double scale;
        bool hit(POINT p) const;
    };
    HWND window;
    HANDLE ready;
    DWORD threadId=0;
    std::thread worker;
    bool installed=false,armed=false;
    std::atomic_bool enabled{false};
    std::shared_ptr<const Pose> pose;
    static thread_local PetMenuInput* active;
    static LRESULT CALLBACK filter(int code,WPARAM message,LPARAM data);
    bool handle(WPARAM message,POINT p);
    void loop();
};
