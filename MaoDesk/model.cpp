#include "model.hpp"

void Track::reset(V p) {
    point=start=end=p; velocity=initialVelocity=endVelocity={}; duration=0; arch=0; target=-999;
    startKeyLanding=keyLanding=0.;
}
void Track::sample(double now) {
    const double landing=target>=0?1.:0.;
    if(duration<=0 || now>=begin+duration) {point=end; velocity=endVelocity; keyLanding=landing;return;}
    double t=unit((now-begin)/duration), u=1-t;
    double smooth=t*t*(3-2*t);
    keyLanding=startKeyLanding+(landing-startKeyLanding)*smooth;
    // Hermite preserves incoming velocity. The arch and its first derivative vanish at both ends.
    point=start+(end-start)*smooth+initialVelocity*(duration*t*u*u);
    velocity=(end-start)*(6*t*u/duration)+initialVelocity*(u*(1-3*t))+endVelocity*smooth;
    point.y-=arch*16*t*t*u*u;
    velocity.y-=arch*32*t*u*(1-2*t)/duration;
}
void Track::aim(int id,V p,double now,double seconds,double lift) {
    if(target==id) return;
    sample(now);
    startKeyLanding=keyLanding;
    target=id; start=point; end=p; initialVelocity=velocity; endVelocity={}; begin=now;
    duration=std::max(.008,seconds); arch=lift;
    const double limit=2.3*length(p-start)/duration;
    double speed=length(initialVelocity);
    if(speed>limit && speed>.01) initialVelocity=initialVelocity*(limit/speed);
}

Model::Model(const Rig& r):rig(r),keys(r.keys.size()) { reset(0); }
void Model::reset(double now) {
    std::fill(keys.begin(),keys.end(),KeyState{});
    for(int i=0;i<2;i++) paws[i].reset(rig.resting[i]);
    gaze=headOffset={}; lean=closure=mousePressure=tail=breathe=0;
    mouseOffset=mouseVelocity=mouseTravel=mouseField={}; mouseAngle=0;
    earAngles={}; reachBlend=hoverReach=mousePawWeight=0;hoverAnchor={};
    inputAt=keyboardAt=pointerAt=reserveAt=mouseMin=hoverSince=hoverExit=-100;
    mouseButtons=0; serial=0; recentKey=-1; hovering=petting=hasPointer=false;
    lastStep=now; nextBlink=now+3.4;
}
bool Model::onKey(unsigned scan,bool down,double now) {
    if(scan>=rig.index.size()) return false;
    int i=rig.index[scan]; if(i<0 || keys[i].down==down) return false;
    auto& k=keys[i]; inputAt=keyboardAt=now;
    if(down) {
        k.travelAtPress=k.travel(now);
        k.pressed=now; k.contact=now+timing.stroke*.001;
        k.order=++serial; recentKey=i; k.lightEnd=k.contact+timing.contact*.001;
    } else {
        k.release=now; k.lightEnd=std::max(k.contact+timing.contact*.001,now);
    }
    k.down=down;
    return true;
}
void Model::onPointer(V local,bool move,int down,int up,double now,std::optional<PointerMotion> motion) {
    if(move) {
        // Time spent asleep predates this gesture; it must not advance the new spring.
        if(now-lastStep>.1 && !active(now)) lastStep=now;
        V delta=motion?motion->delta:(hasPointer?local-pointer:V{});
        V field=motion?motion->field:V{2*local.x/rig.size.x-1,2*local.y/rig.size.y-1};
        mouseField={std::clamp(field.x,-1.,1.),std::clamp(field.y,-1.,1.)};
        double decay=std::exp(-std::max(0.,now-pointerAt)/.115);
        mouseTravel=mouseTravel*decay+delta;
        mouseTravel={std::clamp(mouseTravel.x,-180.,180.),std::clamp(mouseTravel.y,-180.,180.)};
        pointerAt=now;
    }
    pointer=local; hasPointer=true;
    if(move || down || up) inputAt=reserveAt=now;
    if(down) mouseMin=now+timing.mouseGlow*.001;
    mouseButtons=(mouseButtons|down)&~up;
}
void Model::step(double now) {
    double dt=std::clamp(now-lastStep,0.,.100); lastStep=now;
    bool usingMouse=mouseButtons!=0 || now-reserveAt<timing.arbitration*.001;
    const double sinceMove=std::max(0.,now-pointerAt);
    const double follow=mouseButtons?1.:1.-ease((sinceMove-.13)/.30);
    V travel=mouseTravel*std::exp(-sinceMove/.115);
    const double horizontal=(17*mouseField.x+11*std::tanh(travel.x/33.))/28.;
    const double room=horizontal<0?rig.mouse.x-Rig::padLeft:Rig::padRight-rig.mouse.x;
    V destination={horizontal*std::min(room,28.),11*mouseField.y+8*std::tanh(travel.y/28.)};
    destination=destination*follow;
    // Analytic critically damped spring. All reports in a frame feed a single pose.
    constexpr double stiffness=39.;
    V error=mouseOffset-destination, tangent=mouseVelocity+error*stiffness;
    double falloff=std::exp(-stiffness*dt);
    mouseOffset=destination+(error+tangent*dt)*falloff;
    mouseVelocity=(mouseVelocity-tangent*(stiffness*dt))*falloff;
    mouseAngle=approach(mouseAngle,mouseOffset.x*.27+std::clamp(mouseVelocity.x*.027,-5.,5.),dt,.054);
    mousePressure=approach(mousePressure,(mouseButtons || now<mouseMin)?1.:0.,dt,.018);
    std::array<int,2> choice={-1,-1};
    int latest=-1; bool anyDown=false;
    for(size_t i=0;i<keys.size();i++) {
        const auto& k=keys[i]; anyDown|=k.down;
        if(!k.down && now>=k.lightEnd) continue;
        int side=usingMouse || rig.keys[i].rightPaw ? 1:0;
        if(choice[side]<0 || k.order>keys[choice[side]].order) choice[side]=int(i);
        if(latest<0 || k.order>keys[latest].order) latest=int(i);
    }
    const bool waking=anyDown || mouseButtons || now-inputAt<timing.idle*.001;
    bool keyboardReady=anyDown || now-keyboardAt<timing.idle*.001;
    for(int side=0;side<2;side++) {
        Track& paw=paws[side];
        // Move the landing point in place; restarting a reach on every packet never lands.
        if(side==0 && paw.target==-3) {paw.end=mouseContact();paw.endVelocity=mouseVelocity;}
        if(side==0 && usingMouse) {
            paw.aim(-3,mouseContact(),now,timing.reach*.001,4);
            paw.endVelocity=mouseVelocity;
        } else if(choice[side]>=0) {
            int key=choice[side]; auto& k=keys[key];
            // If two transitions arrive between frames, the remainder still lands on the original beat.
            double remain=std::clamp(k.contact-now,.016,timing.stroke*.001);
            double lift=std::min(9.,length(paw.point-rig.keys[key].center)*.17);
            paw.aim(key,rig.keys[key].center,now,remain,lift);
        } else if(waking && keyboardReady)
            paw.aim(-2,rig.tucked[side],now,timing.release*.001,0);
        else if(side==0 && waking && !keyboardReady && paw.target==-3) {
            // Rest on the mouse until the idle timeout when there is no competing keyboard input.
        } else paw.aim(-1,rig.resting[side],now,timing.settle*.001,0);
        paw.sample(now);
    }
    // Hit testing uses the stationary pointer in world space and the moving head in local space.
    V hit=rig.seat+rotate(pointer-headOffset-rig.seat,-lean);
    bool inside=hasPointer && hit.x>=rig.forehead[0].x && hit.x<=rig.forehead[1].x
        && hit.y>=rig.forehead[0].y && hit.y<=rig.forehead[1].y;
    if(inside && !hovering) {
        hoverSince=now; hoverAnchor=pointer; hoverReach=reachBlend;
    }
    if(hovering && length(pointer-hoverAnchor)<5.) inside=true;
    if(!inside && hovering) hoverExit=now;
    hovering=inside;
    if(inside && now-hoverSince>=timing.pet*.001) petting=true;
    if(!inside && now-hoverExit>=.180) petting=false;
    if(now>nextBlink+.19) nextBlink=now+3.5+.85*(.5+.5*std::sin(now*3.71));
    double lid=petting?1.:0.;
    if(now>=nextBlink && now<nextBlink+.19) {
        double phase=(now-nextBlink)/.19; lid=std::max(lid,std::sin(3.14159265*phase));
    }
    closure=approach(closure,lid,dt,lid>closure?.025:.032);
    V eye=fromHead(rig.head), direction{};
    bool tracking=hasPointer && (mouseButtons || now-pointerAt<timing.arbitration*.001);
    if(tracking) direction=pointer-eye;
    else if(latest>=0) direction=rig.keys[latest].center-eye;
    else if(recentKey>=0 && now-keyboardAt<.30) direction=rig.keys[recentKey].center-eye;
    double d=length(direction);
    V want=d>0 ? direction*(std::min(1.,d/49.)/d):V{};
    gaze.x=approach(gaze.x,want.x,dt,timing.gaze*.00032);
    gaze.y=approach(gaze.y,want.y,dt,timing.gaze*.00032);
    // The pad centre is a fixed reference. Reaching its near edge asks less of the chest.
    const double mouseSpan=std::max(1.,rig.resting[0].x-rig.mouse.x);
    const bool pawOnMouse=paws[0].target==-3;
    mousePawWeight=approach(mousePawWeight,pawOnMouse?1.:0.,dt,pawOnMouse?.032:.055);
    double extension=pawOnMouse?
        std::clamp((rig.resting[0].x-paws[0].point.x)/mouseSpan,0.,1.12):0.;
    if(hovering) extension=hoverReach;
    reachBlend=approach(reachBlend,extension,dt,extension>reachBlend?.037:.070);
    double keyPull=0;
    for(int i=0;i<2;i++) if(paws[i].target>=0) keyPull+=(paws[i].point.x-rig.resting[i].x)*.026;
    lean=approach(lean,std::clamp(keyPull-3.25*reachBlend+mouseOffset.x*.017,-4.3,3.6),dt,.052);
    headOffset.x=approach(headOffset.x,-49.*reachBlend+gaze.x*1.65+mouseOffset.x*.072,dt,.039);
    headOffset.y=approach(headOffset.y,8.2*reachBlend+gaze.y*1.35+mouseOffset.y*.055+breathe+(petting?1.1:0),dt,.052);
    const double earTurn=std::clamp(gaze.x*1.8+mouseVelocity.x*.009,-3.5,3.5);
    earAngles[0]=approach(earAngles[0],earTurn-closure*6.-reachBlend*1.8,dt,.092);
    earAngles[1]=approach(earAngles[1],earTurn+closure*5.+reachBlend*1.4,dt,.109);
    tail=approach(tail,waking?std::sin(now*3.2)*2.1+lean*.65-mouseOffset.x*.11:0.,dt,.105);
    breathe=approach(breathe,waking?std::sin(now*2.8)*.52:0.,dt,.1);
}
bool Model::active(double now) const {
    if(mouseButtons || now-inputAt<timing.idle*.001+timing.settle*.001+.25) return true;
    for(const auto& k:keys) if(k.down) return true;
    if(hovering && !petting) return true;
    if((petting && !hovering) || (petting && closure<.998) || (!petting && closure>.002)) return true;
    return now>=nextBlink-.025 && now<=nextBlink+.35;
}
