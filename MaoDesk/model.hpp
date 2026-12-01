#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

struct V {
    double x = 0, y = 0;
    V operator+(V b) const { return {x+b.x,y+b.y}; }
    V operator-(V b) const { return {x-b.x,y-b.y}; }
    V operator*(double s) const { return {x*s,y*s}; }
};
inline double length(V p) { return std::hypot(p.x,p.y); }
inline double unit(double s) { return std::clamp(s,0.,1.); }
inline double ease(double t) { t=unit(t); return t*t*(3-2*t); }
inline V rotate(V v, double degrees) {
    double a=degrees*0.017453292519943295;
    return {v.x*std::cos(a)-v.y*std::sin(a),v.x*std::sin(a)+v.y*std::cos(a)};
}
inline double approach(double from,double to,double dt,double tau) {
    return to+(from-to)*std::exp(-dt/std::max(tau,.001));
}
struct Key { unsigned scan; std::wstring name; V center; std::array<V,4> face; bool accent,rightPaw; };
struct Rig {
    // Centre limits leave room for the tilted shell and a gutter beside the keyboard.
    static constexpr double padLeft=23.,padRight=70.;
    V size,seat,head,mouse;
    std::array<V,2> shoulders,resting,tucked,forehead;
    std::vector<Key> keys;
    std::array<int,768> index{};
    static Rig load();
};
struct Timing {
    int contact=35, mouseGlow=50, stroke=46, reach=110, release=76;
    int gaze=78, pet=120, arbitration=180, idle=900, settle=180;
};
struct KeyState {
    bool down=false;
    double pressed=-100, contact=-100, release=-100, lightEnd=-100;
    double travelAtPress=0;
    unsigned long long order=0;
    double travel(double now) const {
        if(!order) return 0.;
        if(!down && now>=lightEnd) return 1.-ease((now-lightEnd)/.074);
        const double descent=std::clamp((contact-pressed)*.55,.008,.025);
        return travelAtPress+(1.-travelAtPress)*ease((now-contact+descent)/descent);
    }
    double badge(double now) const {
        if (now<contact) return 0;
        if (down) return 1;
        double end=std::min(std::max(release,contact)+.260,release+.300);
        return 1-unit((now-end+.100)/.100);
    }
    double glow(double now) const {
        if (!order || now<pressed) return 0;
        return down ? 1. : 1.-ease((now-lightEnd-.095)/.115);
    }
};
struct Track {
    V point{},velocity{},start{},initialVelocity{},end{},endVelocity{};
    double begin=0,duration=0,arch=0;
    double keyLanding=0,startKeyLanding=0;
    int target=-999;
    void reset(V p);
    void sample(double now);
    void aim(int id,V p,double now,double seconds,double lift);
};
struct PointerMotion {
    V delta;       // Relative travel, independent of the pet's zoom.
    V field;       // Cursor position on the current monitor, from -1 to +1.
};
struct Model {
    const Rig& rig;
    Timing timing;
    explicit Model(const Rig& r);
    std::vector<KeyState> keys;
    std::array<Track,2> paws;
    V pointer{},gaze{},headOffset{};
    V mouseOffset{}, mouseVelocity{}, mouseTravel{}, mouseField{};
    std::array<double,2> earAngles{};
    double reachBlend=0,hoverReach=0,mousePawWeight=0;
    V hoverAnchor{};
    double mouseAngle=0;
    double lean=0, closure=0,mousePressure=0, tail=0, breathe=0;
    double pointerAt=-100, reserveAt=-100, inputAt=-100, keyboardAt=-100, mouseMin=-100;
    double hoverSince=-100, hoverExit=-100, nextBlink=3.4, lastStep=0;
    int mouseButtons=0, recentKey=-1;
    unsigned long long serial=0;
    bool hovering=false,petting=false,hasPointer=false;
    void reset(double now);
    bool onKey(unsigned scan,bool down,double now);
    void onPointer(V local,bool move,int down,int up,double now,std::optional<PointerMotion> motion={});
    void step(double now);
    bool active(double now) const;
    V mouseCenter() const { return rig.mouse+mouseOffset; }
    double mouseRotation() const { return 14.+mouseAngle; }
    V mouseSurfaceCenter() const { return mouseCenter()+V{0,mousePressure*1.4}; }
    V mouseContact() const { return mouseSurfaceCenter()+rotate({-1.,-7.5},mouseRotation()); }
    V fromHead(V p) const { return rig.seat+rotate(p-rig.seat,lean)+headOffset; }
    V fromBody(V p) const {
        const double neckHeight=std::max(1.,rig.seat.y-rig.head.y-40.);
        const double influence=ease((rig.seat.y-p.y)/neckHeight);
        const V radius=p-rig.seat;
        // Carry the rib cage into a reach while the pelvis stays seated.
        const double chestWeight=influence*(influence+.72*unit(reachBlend)*(1.-influence));
        return p+(rotate(radius,lean)-radius)*influence+headOffset*chestWeight;
    }
};
