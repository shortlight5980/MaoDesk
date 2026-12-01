#pragma once
#include "model.hpp"

struct Contour {
    std::array<V,128> vertices{};
    size_t count=0;
    V low{},high{};
    void begin(V p) {count=0;low=high=p;add(p);}
    void add(V p) {
        if(count>=vertices.size()) return;
        vertices[count++]=p;
        low={std::min(low.x,p.x),std::min(low.y,p.y)};
        high={std::max(high.x,p.x),std::max(high.y,p.y)};
    }
    bool contains(V p) const {
        if(!count || p.x<low.x || p.x>high.x || p.y<low.y || p.y>high.y) return false;
        bool inside=false;
        for(size_t i=0,j=count-1;i<count;j=i++) {
            V a=vertices[i],b=vertices[j];
            if((a.y>p.y)!=(b.y>p.y) && p.x<(b.x-a.x)*(p.y-a.y)/(b.y-a.y)+a.x) inside=!inside;
        }
        return inside;
    }
};

struct CatOutline {
    const Contour *head=nullptr,*board=nullptr;
    const std::array<Contour,2>* ears=nullptr;
    std::array<V,2> earRoots{};
    std::array<double,2> earAngles{};
    Contour tail,body;
    std::array<Contour,2> paws;
    V seat{},headOffset{};
    double lean=0;
    bool contains(V p) const {
        if(!head) return false;
        V face=seat+rotate(p-headOffset-seat,-lean);
        if(head->contains(face) || paws[0].contains(p) || paws[1].contains(p)) return true;
        if(ears) for(int i=0;i<2;i++) {
            V ear=earRoots[i]+rotate(face-earRoots[i],-earAngles[i]);
            if((*ears)[i].contains(ear)) return true;
        }
        return !board->contains(p) && (body.contains(p) || tail.contains(p));
    }
};
