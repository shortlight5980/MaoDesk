#include "desktop.hpp"
#include <dwmapi.h>
#include <psapi.h>

namespace {
constexpr unsigned F=0x21,J=0x24,A=0x1e,S=0x1f,Shift=0x2a;
struct Checks {
    std::vector<std::pair<std::string,bool>> results;
    void expect(std::string name,bool passed){results.emplace_back(std::move(name),passed);}
    bool ok() const {return std::all_of(results.begin(),results.end(),[](auto& v){return v.second;});}
};
void advance(Model& m,double until) {
    while(m.lastStep+1./240<until) m.step(m.lastStep+1./240);
    m.step(until);
}
Checks functional(const Rig& r,const fs::path& folder) {
    Checks test;Model m(r);
    int f=r.index[F],j=r.index[J];
    test.expect("mirrored physical keys",r.keys[f].rightPaw && !r.keys[j].rightPaw && r.keys[f].center.x>r.keys[j].center.x);
    const auto& esc=r.keys[r.index[0x01]];
    const auto& enter=r.keys[r.index[0x1c]];
    test.expect("Escape is at the viewer's lower right and Enter is the wide key on the left",
        esc.name==L"Esc" && esc.rightPaw && esc.center.x>r.keys[r.index[0x3b]].center.x &&
        esc.center.y>r.keys[r.index[0x29]].center.y &&
        enter.name==L"Enter" && !enter.rightPaw && enter.center.x<r.keys[r.index[0x28]].center.x &&
        enter.center.y<esc.center.y &&
        length(enter.face[1]-enter.face[0])>1.8*length(esc.face[1]-esc.face[0]));
    bool alternates=true;
    for(int i=0;i<10;i++) {
        double t=.04+i*.18;int scan=i%2?J:F,side=i%2?0:1;
        m.onKey(scan,true,t);m.step(t);advance(m,t+.056);
        alternates&=length(m.paws[side].point-r.keys[r.index[scan]].center)<.15;
        m.onKey(scan,false,t+.059);advance(m,t+.15);
    }
    test.expect("ten alternating strikes land on key centres",alternates);
    m.reset(0);m.onKey(F,true,.01);m.step(.01);advance(m,.06);
    test.expect("held key ignores typematic make",!m.onKey(F,true,.45) && m.keys[f].order==1);
    advance(m,1.05);test.expect("hold remains in contact",length(m.paws[1].point-r.keys[f].center)<.1);
    m.onKey(F,false,1.05);advance(m,1.14);
    test.expect("badge survives paw retraction",length(m.paws[1].point-r.tucked[1])<.2 && m.keys[f].badge(1.14)>.98);
    advance(m,1.34);test.expect("badge clears after release",m.keys[f].badge(1.34)==0);
    m.reset(0);m.onKey(F,true,.001);m.onKey(F,false,.003);m.step(.004);advance(m,.051);
    test.expect("sub-frame press remains visible for 35 ms",m.keys[f].glow(.080)>.99 && length(m.paws[1].point-r.keys[f].center)<.15);
    test.expect("sub-frame press badge clears within 300 ms of release",m.keys[f].badge(.304)==0);
    const auto& cap=m.keys[f];
    const double halfReturn=cap.lightEnd+.037;
    const double midTravel=cap.travel(halfReturn);
    test.expect("short taps bottom out at paw contact then rise while still lit",
        cap.travel(.001)==0. && cap.travel(cap.contact-.012)>.1 && cap.travel(cap.contact-.012)<.9 &&
        cap.travel(cap.contact)>.999 && cap.travel(cap.lightEnd)>.999 && std::abs(midTravel-.5)<.001 &&
        cap.travel(cap.lightEnd+.080)==0. && cap.glow(cap.lightEnd+.080)>.99);
    m.onKey(F,true,halfReturn);
    test.expect("repeated press starts at the current cap height and stays down while held",
        std::abs(cap.travel(halfReturn)-midTravel)<.001 && cap.travel(halfReturn+.07)>.999 && cap.travel(1.2)>.999);
    m.reset(0);m.onKey(F,true,.001);m.onKey(J,true,.002);m.step(.002);advance(m,.08);
    test.expect("simultaneous keyboard paws",m.paws[0].target==j && m.paws[1].target==f);
    m.onPointer({350,50},true,1,0,.1);advance(m,.27);
    test.expect("mouse plus typing and independent gaze",m.paws[0].target==-3 && m.paws[1].target==j && m.gaze.x>.6 && m.gaze.y<0);
    m.onPointer({350,50},false,0,1,.28);advance(m,.43);
    test.expect("mouse ownership debounce",m.paws[0].target==-3);
    advance(m,.52);test.expect("left paw returns to held keyboard zone",m.paws[0].target==j && m.paws[1].target==f);
    m.reset(0);V forehead=(r.forehead[0]+r.forehead[1])*.5;
    m.onPointer(forehead,true,0,0,.01);m.step(.01);advance(m,.09);
    test.expect("quick passing does not close eyes",!m.petting && m.closure<.1);
    advance(m,.24);m.onPointer(forehead,false,1,0,.241);m.onPointer(forehead,false,0,1,.249);advance(m,.28);
    test.expect("petting and mouse light can overlap",m.closure>.96 && m.mousePressure>.8 && m.mouseMin>=.290);
    m.onPointer({500,0},true,0,0,.30);advance(m,.43);
    test.expect("petting exit hysteresis",m.petting);
    advance(m,.61);test.expect("eyelid opens and gaze stays inside ellipse",m.closure<.05 && length(m.gaze)<=1.00001);
    m.reset(0);m.onKey(Shift,true,.01);m.step(.01);bool modifier=true;
    for(int i=0;i<24;i++) {
        double t=.07+i*.125;unsigned scan=i%2?A:S;
        m.onKey(scan,true,t);m.step(t);advance(m,t+.055);
        auto before=m.paws[1].point;m.onKey(scan,false,t+.056);m.step(t+.056);
        modifier&=m.keys[r.index[Shift]].down && length(m.paws[1].point-before)<8.;
        advance(m,t+.118);
    }
    m.onKey(Shift,false,3.08);advance(m,4.27);
    test.expect("modifier plus burst returns to seated pose",modifier && length(m.paws[0].point-r.resting[0])<.1 && length(m.paws[1].point-r.resting[1])<.1);
    m.reset(0);m.onKey(F,true,.01);m.step(.01);advance(m,.033);
    V before=m.paws[1].point;m.onKey(A,true,.033);m.step(.033);
    test.expect("retargeting is position continuous",length(m.paws[1].point-before)<.0001);
    m.reset(1);test.expect("reset clears input, labels and pose",!m.keys[f].down && m.mouseButtons==0 && m.keys[f].order==0 && !m.petting);
    test.expect("idle frame clock can sleep",!m.active(1.5));
    m.reset(0);
    bool attached=true,continuous=true;
    V right, left;
    for(int n=1;n<=72;n++) {
        double t=n/120.;
        int direction=n<=36?1:-1;
        V before=m.paws[0].point;
        m.onPointer({312,66},true,0,0,t,PointerMotion{{direction*5.,direction*4.},{direction*.55,direction*.65}});
        m.step(t);
        if(n>16) attached&=length(m.paws[0].point-m.mouseContact())<.01;
        if(n>16) continuous&=length(m.paws[0].point-before)<6.;
        if(n==36) right=m.mouseOffset;
        if(n==72) left=m.mouseOffset;
    }
    test.expect("ongoing mouse motion drives both axes and reverses",right.x-left.x>29 && right.y-left.y>20);
    test.expect("paw stays attached through reversals",attached && continuous);
    m.onKey(F,true,.61);advance(m,.70);
    test.expect("opposite paw types during moving mouse ownership",m.paws[0].target==-3 && m.paws[1].target==f);
    m.onKey(F,false,.71);advance(m,2.1);
    test.expect("mouse and reaching paw settle after a gesture",length(m.mouseOffset)<.01 && length(m.paws[0].point-r.resting[0])<.01 && !m.active(2.1));
    auto reportRate=[&](int count){
        Model sim(r);
        for(int n=1;n<=count;n++){
            double t=.4*n/count;
            sim.onPointer({312,66},true,0,0,t,PointerMotion{{120./count,80./count},{.4,.3}});
            if(n%(count/24)==0) sim.step(t);
        }
        return sim.mouseOffset;
    };
    test.expect("mouse response consistent across different reporting rates",length(reportRate(48)-reportRate(384))<.7);
    m.onPointer({-400,-300},true,0,0,2.2,PointerMotion{{40000,-80000},{1,-1}});advance(m,2.29);
    test.expect("large raw deltas remain inside mouse pad",std::abs(m.mouseOffset.x)<=28.01 && std::abs(m.mouseOffset.y)<=19.01);
    m.reset(3);test.expect("reset clears mouse motion history",length(m.mouseOffset)+length(m.mouseVelocity)+length(m.mouseTravel)==0);
    m.onPointer({360,285},true,0,0,5.,PointerMotion{{100,70},{1,1}});m.step(5.);
    double first=length(m.mouseOffset);m.step(5.+1./60);
    test.expect("wake from idle starts a fresh mouse glide",first<.1 && length(m.mouseOffset)>1 && length(m.mouseOffset)<7);
    m.reset(0);
    m.onPointer({350,120},true,0,0,.01,PointerMotion{{0,0},{0,0}});m.step(.01);advance(m,.15);
    const double lookWhileReaching=m.gaze.x;
    advance(m,.45);
    V movedHead=m.fromHead(r.head),shoulder=m.fromBody(r.shoulders[0]),hip=m.fromBody(r.seat);
    test.expect("B reach follows the two registered poses",r.head.x-movedHead.x>52 && r.head.x-movedHead.x<66
        && movedHead.y>r.head.y+5 && shoulder.x<r.shoulders[0].x-20 && length(hip-r.seat)<.01);
    test.expect("ears follow the lean and pupils can look the other way",std::abs(m.earAngles[0]-m.earAngles[1])>1 && lookWhileReaching>.5);
    advance(m,.973);
    V returning=m.paws[0].point,faceBefore=m.fromHead(r.head);
    m.onPointer({320,48},true,0,0,.973,PointerMotion{{-12,3},{-.2,.1}});m.step(.973);
    test.expect("mouse interrupts a returning paw without a position jump",returning.x>m.mouseContact().x+5
        && length(m.paws[0].point-returning)<.001 && length(m.fromHead(r.head)-faceBefore)<.001);
    advance(m,1.14);
    test.expect("interrupted reach lands again",length(m.paws[0].point-m.mouseContact())<.01);
    m.reset(0);m.onPointer(forehead,true,0,0,.01);m.step(.01);advance(m,.5);
    test.expect("stationary forehead remains under the cursor through petting",m.petting && m.closure>.99
        && length(m.fromHead(forehead)-forehead)<5 && m.earAngles[0]<-3 && m.earAngles[1]>3);
    Art painted(r);painted.resize(384,320);
    auto countLit=[&](const Key& key) {
        double scale=painted.width/r.size.x;
        V low=key.face[0], high=low;
        for(V p:key.face) {
            low={std::min(low.x,p.x),std::min(low.y,p.y)};
            high={std::max(high.x,p.x),std::max(high.y,p.y)};
        }
        int lit=0;
        for(int y=int(low.y*scale);y<=int(high.y*scale);y++)
            for(int x=int(low.x*scale);x<=int(high.x*scale);x++) {
                unsigned rgb=painted.pixels()[y*painted.width+x];
                int red=(rgb>>16)&255,green=(rgb>>8)&255,blue=rgb&255;
                if(green>115 && green>red+24 && green>blue+56) ++lit;
            }
        return lit;
    };
    for(double scale:{zoomStops.front(),1.}) {
        painted.resize(int(r.size.x*scale),int(r.size.y*scale));
        m.reset(0);painted.draw(m,0,false);
        painted.png(folder/(scale<1.?L"mini-rest.png":L"normal-rest.png"));
        bool visible=true,touching=true;
        for(const auto& key:r.keys) {
            m.reset(0);m.onKey(key.scan,true,.01);m.step(.01);advance(m,.17);
            painted.draw(m,.17,false);
            visible&=countLit(key)>=(scale<1.?4:12);
            const auto& foot=painted.catOutline().paws[key.rightPaw?1:0];
            touching&=foot.contains((key.face[0]+key.face[1])*.5);
            if(key.scan==0x1c) painted.png(folder/(scale<1.?L"mini-down.png":L"normal-down.png"));
        }
        test.expect(scale<1.?"every held key shows lit pixels at mini size":"every held key shows lit pixels at normal size",visible);
        test.expect(scale<1.?"mini paw touches the rear edge of every held cap":"normal paw touches the rear edge of every held cap",touching);
    }
    m.reset(0);m.onKey(F,true,.01);m.step(.01);painted.draw(m,.01,false);
    bool immediate=countLit(r.keys[f])>=12 && m.keys[f].glow(.01)==1.;
    m.onKey(F,false,.014);
    const double lifted=m.keys[f].lightEnd+m.timing.release*.001+1./120;
    advance(m,lifted);painted.draw(m,lifted,false);
    bool released=countLit(r.keys[f])>=12 && length(m.paws[1].point-r.tucked[1])<.3;
    advance(m,.35);painted.draw(m,.35,false);
    test.expect("fast taps light immediately, outlast the lifted paw, then clear",immediate && released && !countLit(r.keys[f]));
    m.reset(0);m.onPointer({330,55},true,0,0,.01);m.step(.01);advance(m,.32);
    painted.draw(m,.32,false);
    const auto& contour=painted.catOutline();
    test.expect("painted B head, hip and reaching paw share the menu silhouette",
        contour.contains(m.fromHead(r.head)) && contour.contains(m.fromBody({189,200}))
        && contour.contains(m.paws[0].point) && !contour.contains({310,281}) && !contour.contains({43,30}));
    painted.resize(768,640);
    // Freeze the paw pose and lamp color to measure only the moving face of the space bar.
    const auto& space=r.keys[r.index[0x39]];
    auto faceHeight=[&](double now) {
        painted.draw(m,now,false);
        double total=0.;int samples=0;
        for(int y=int(space.center.y*2)-14;y<=int(space.center.y*2)+14;y++)
            for(int x=int(space.center.x*2)-60;x<=int(space.center.x*2)+60;x++) {
                const unsigned rgb=painted.pixels()[y*painted.width+x];
                const int red=(rgb>>16)&255,green=(rgb>>8)&255,blue=rgb&255;
                if(green>218 && green>red+26 && green>blue+65) {total+=y+.5;++samples;}
            }
        return samples>80 ? total/(2*samples) : -1.;
    };
    m.reset(0);m.onKey(space.scan,true,.01);
    const double raised=faceHeight(.01),pressed=faceHeight(.09);
    m.onKey(space.scan,false,.16);
    const double recovered=faceHeight(.24);
    test.expect("lit key surface visibly descends and rises independently of its light",
        raised>0. && pressed-raised>.8 && pressed-raised<2. && std::abs(recovered-raised)<.1);
    auto readCrown=[&] {
        std::array<unsigned,32*24> patch;
        int left=int(std::round((r.head.x-8)*2)),top=int(std::round((r.head.y-37)*2));
        for(int row=0;row<24;row++)
            std::copy_n(painted.pixels()+(top+row)*painted.width+left,32,patch.begin()+row*32);
        return patch;
    };
    m.reset(0);
    painted.draw(m,0,false);
    const auto crown=readCrown();
    bool stableCrown=true;
    for(auto angles:{std::array<double,2>{-10.5,9.5},{3.5,-3.5},{-4.5,2.8}}) {
        m.earAngles=angles;
        painted.draw(m,0,false);
        stableCrown&=readCrown()==crown;
    }
    test.expect("ear swivels leave the exposed forehead pixels fixed",stableCrown);
    m.reset(0);
    const std::array<V,4> padCorners={V{-1.,1.},V{1.,1.},V{1.,-1.},V{-1.,-1.}};
    V farHead,nearHead,farShoulder,nearShoulder;
    double largestNotch=0.,largestSlip=0.;
    bool shellClear=true,wheelForward=true;
    auto leftPixel=[&](int row) {
        const unsigned* pixels=painted.pixels()+row*painted.width;
        int x=0;
        while(x<painted.width && (pixels[x]>>24)<192) ++x;
        return x*.5; // This pass draws at two pixels per rig unit.
    };
    for(int frame=0;frame<144;frame++) {
        const double t=frame/60.;
        const int corner=frame/36;
        const V direction=padCorners[corner];
        m.onPointer({330,75},true,frame==44?1:0,frame==77?1:0,t,
            PointerMotion{direction*9.,direction});
        if(frame==70 || frame==90) m.onKey(F,frame==70,t);
        m.step(t);
        if(frame<14) continue;
        painted.draw(m,t,false);
        const V center=m.mouseSurfaceCenter();
        // The shell and its outline fit inside a 20.5-DIP circle at every angle.
        shellClear&=center.x-20.5>=2. && center.x+20.5<=painted.catOutline().board->low.x-2.;
        if(frame%12==11) {
            int samples=0;double wheelY=0.;
            for(int y=int((center.y-20)*2);y<int((center.y+20)*2);y++)
                for(int x=int((center.x-20)*2);x<int((center.x+20)*2);x++)
                    if((painted.pixels()[y*painted.width+x]&0xffffff)==0xf2ad11) {
                        wheelY+=rotate(V{(x+.5)/2,(y+.5)/2}-center,-m.mouseRotation()).y;
                        ++samples;
                    }
            wheelForward&=samples>=30 && wheelY>5.*samples && wheelY<11.*samples;
        }
        const V shoulder=m.fromBody(r.shoulders[0]);
        for(int row=int((shoulder.y-10)*2);row<int((shoulder.y+40)*2);row+=2) {
            // A sudden inward fold shows up as a peak between its two neighbours.
            const double notch=leftPixel(row)-(leftPixel(row-12)+leftPixel(row+12))*.5;
            largestNotch=std::max(largestNotch,notch);
        }
        const V local=rotate(m.paws[0].point-m.mouseSurfaceCenter(),-m.mouseRotation());
        largestSlip=std::max(largestSlip,length(local-V{-1.,-7.5}));
        if(frame==35) {farHead=m.fromHead(r.head);farShoulder=shoulder;}
        if(frame==71) {nearHead=m.fromHead(r.head);nearShoulder=shoulder;}
    }
    test.expect("near and far pad positions recruit different amounts of head and shoulder travel",
        nearHead.x-farHead.x>15. && nearShoulder.x-farShoulder.x>9.);
    test.expect("the chest-to-foreleg silhouette has no sharp inward fold across mouse reversals",largestNotch<=1.5);
    test.expect("the paw stays on the same patch of the turning mouse during clicks and typing",largestSlip<.02);
    test.expect("rotating mouse shell clears the board and canvas edges throughout corner sweeps",shellClear);
    test.expect("wheel remains visible on the audience-facing half of the moving mouse",wheelForward);
    m.reset(0);
    bool broadSeat=true, plantedFeet=true,cleanNeck=true,armsBelowHead=true;
    constexpr std::array<unsigned,8> seatedKeys={A,J,F,0x26,S,J,A,F};
    for(int frame=0;frame<140;frame++) {
        const double now=frame/60.;
        if(frame<int(seatedKeys.size())*8) {
            const unsigned scan=seatedKeys[frame/8];
            if(frame%8==0) m.onKey(scan,true,now);
            if(frame%8==4) m.onKey(scan,false,now);
        }
        if(frame>=32 && frame<48) {
            double direction=frame<40?1.:-1.;
            m.onPointer({320,70},true,0,0,now,PointerMotion{{8*direction,6*direction},{.9*direction,.8*direction}});
        }
        m.step(now);
        painted.draw(m,now,false);
        const auto& body=painted.catOutline().body;
        // Sample the torso itself so a foreground paw cannot hide a notch.
        for(int x=-26;x<=26;x+=2)
            broadSeat&=body.contains(r.seat+V{double(x),-2.});
        broadSeat&=body.contains(r.seat+V{0,1}) && !body.contains(r.seat+V{0,4});
        for(double x:{-40.,40.})
            plantedFeet&=body.contains(r.seat+V{x,5}) && !body.contains(r.seat+V{x,7});
        for(const auto& arm:painted.catOutline().paws) {
            for(size_t i=0;i<arm.count;i++) {
                V local=r.seat+rotate(arm.vertices[i]-m.headOffset-r.seat,-m.lean);
                armsBelowHead&=local.y>r.head.y+50.;
            }
        }
        // Below the jaw, even a faint detached pixel shows against a light desktop.
        for(int side:{-1,1}) for(int dx=38;dx<=50;dx++) for(int dy=42;dy<=46;dy++) {
            V world=m.fromHead(r.head+V{double(side*dx),double(dy)});
            int x=int(world.x*2),y=int(world.y*2);
            V pixel={(x+.5)/2,(y+.5)/2};
            if(!body.contains(pixel+V{1.,0}) && !body.contains(pixel-V{1.,0}))
                cleanNeck&=(painted.pixels()[y*painted.width+x]>>24)<=12 && !painted.catOutline().contains(pixel);
        }
    }
    test.expect("belly keeps a broad shallow arc through typing and retraction",broadSeat);
    test.expect("both hind feet keep their contact height through typing and mouse reaches",plantedFeet);
    test.expect("below the jaw both pixels and menu hits stay on the torso during combined input",cleanNeck);
    test.expect("both painted forelegs clear the head throughout strikes and mouse reversals",armsBelowHead);
    return test;
}
class Deadline {
public:
    Deadline(){timer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
        if(!timer) timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);}
    ~Deadline(){if(timer) CloseHandle(timer);}
    void wait(double deadline) {
        double left=deadline-clockSeconds();if(left<=0) return;
        if(!timer) {Sleep(DWORD(std::ceil(left*1000)));return;}
        LARGE_INTEGER duration;duration.QuadPart=-std::max(1LL,static_cast<long long>(left*1e7));
        if(SetWaitableTimer(timer,&duration,0,nullptr,nullptr,FALSE)) WaitForSingleObject(timer,100);
    }
private:HANDLE timer=nullptr;
};
struct Bench {
    Latency latency;std::vector<double> intervals, draws;
    double refresh=0,working=0,privateBytes=0;
};
Bench pace60(const Rig& r) {
    Bench b;Model m(r);Art art(r);art.resize(384,320);Deadline wait;
    WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=L"MaoDesk.IsolatedRenderProbe";wc.hInstance=GetModuleHandleW(nullptr);RegisterClassW(&wc);
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    POINT loc{std::max(work.left,work.right-410),std::max(work.top,work.bottom-345)};
    HWND h=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
        wc.lpszClassName,L"小猫动效验证",WS_POPUP,loc.x,loc.y,384,320,nullptr,nullptr,wc.hInstance,nullptr);
    if(!h) throw std::runtime_error("Could not create check surface");
    m.reset(clockSeconds());art.draw(m,clockSeconds(),true,false,0);art.present(h,loc);ShowWindow(h,SW_SHOWNOACTIVATE);
    DWM_TIMING_INFO info{};info.cbSize=sizeof(info);
    if(SUCCEEDED(DwmGetCompositionTimingInfo(nullptr,&info)) && info.rateRefresh.uiDenominator)
        b.refresh=double(info.rateRefresh.uiNumerator)/info.rateRefresh.uiDenominator;
    int sample=0;double received=0;
    auto slot=clockSeconds()+.04;double last=0;
    for(int frame=0;frame<412;frame++,slot+=1./60) {
        MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        bool down=frame>=12 && (frame-12)%4==0;
        bool up=frame>=12 && (frame-12)%4==2;
        int code=sample%2?J:F;
        if(down) {
            double phase=(1+((sample*37)%98))*.000164;
            wait.wait(slot-phase);received=clockSeconds();m.onKey(code,true,received);m.step(received);
            b.latency.received(received);
        }
        if(up) m.onKey((sample-1)%2?J:F,false,clockSeconds());
        wait.wait(slot);
        double start=clockSeconds();m.step(start);art.draw(m,start,true);
        if(!art.present(h,loc)) throw std::runtime_error("Transparent layer submit failed");
        auto sent=clockSeconds();if(frame>=12){b.draws.push_back((sent-start)*1000);if(last) b.intervals.push_back((sent-last)*1000);last=sent;}
        b.latency.submitted(sent);
        if(down) sample++;
        if(clockSeconds()-slot>.050) slot=clockSeconds();
    }
    PROCESS_MEMORY_COUNTERS_EX mem{};mem.cb=sizeof(mem);
    if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem))){
        b.working=mem.WorkingSetSize/1048576.;b.privateBytes=mem.PrivateUsage/1048576.;
    }
    DestroyWindow(h);return b;
}
}
int selfCheck(const Rig& rig,const fs::path& folder) {
    auto tests=functional(rig,folder);auto bench=pace60(rig);
    bench.latency.exportCsv(folder/L"bench-samples.csv");
    std::ofstream out(folder/L"checks.json",std::ios::binary);out<<std::fixed<<std::setprecision(3);
    out<<"{\n  \"motion\": {";
    for(size_t i=0;i<tests.results.size();i++) out<<(i?",":"")<<"\n    \""<<tests.results[i].first<<"\": "<<(tests.results[i].second?"true":"false");
    auto samples=bench.latency.values();
    out<<"\n  },\n  \"synthetic_60hz\": {\"samples\": "<<samples.size()<<", \"display_hz\": "<<bench.refresh
        <<", \"submit_p50_ms\": "<<Latency::percentile(samples,.50)<<", \"submit_p95_ms\": "<<Latency::percentile(samples,.95)
        <<", \"draw_submit_p95_ms\": "<<Latency::percentile(bench.draws,.95)<<", \"frame_interval_p95_ms\": "<<Latency::percentile(bench.intervals,.95)
        <<", \"process_working_set_mib\": "<<bench.working<<", \"private_commit_mib\": "<<bench.privateBytes<<"}\n}\n";
    return (tests.ok() && samples.size()==100 && Latency::percentile(samples,.95)<=50.)?0:1;
}
int makePreview(const Rig& r,const fs::path& folder) {
    Model model(r);Art art(r);art.resize(576,480);
    auto keyboard=[&](unsigned key,bool down,double t){model.onKey(key,down,t);model.step(t);};
    constexpr unsigned riff[]={F,J,S,A,0x01,0x1c,A,J};
    for(int i=0;i<=360;i++){
        double t=i/60.;
        if(i>=12 && i<85) {
            double angle=(t-.20)*6.1;
            V field={.9*std::sin(angle),-.82*std::cos(angle)};
            model.onPointer({194+260*field.x,90+130*field.y},true,0,0,t,
                PointerMotion{{12*std::cos(angle),8*std::sin(angle)},field});
        }
        if(i==63) model.onPointer(model.pointer,false,1,0,t);
        if(i==69) model.onPointer(model.pointer,false,0,1,t);
        if(i>=90 && i<234){
            int p=(i-90)%12;unsigned scan=riff[((i-90)/12)%8];
            if(p==0) keyboard(scan,true,t);
            if(p==6) keyboard(scan,false,t);
        }
        if(i>=162 && i<234) model.onPointer({300+72*std::cos(t*4.8),67+45*std::sin(t*4.8)},true,0,0,t);
        if(i>=238 && i<276) {
            V touch=model.fromHead((r.forehead[0]+r.forehead[1])*.5);
            model.onPointer(touch,true,0,0,t,PointerMotion{{0,0},{0,0}});
        }
        if(i==254) model.onPointer(model.pointer,false,1,0,t);
        if(i==259) model.onPointer(model.pointer,false,0,1,t);
        if(i==277) model.onPointer({240,25},true,0,0,t);
        model.step(t);
        art.draw(model,t,true);
        wchar_t name[32];swprintf_s(name,L"frame-%03d.png",i);art.png(folder/name);
    }
    return 0;
}
