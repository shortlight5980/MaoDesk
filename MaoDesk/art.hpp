#pragma once
#include "platform.hpp"
#include "hit.hpp"
#include <d2d1.h>
#include <dwrite.h>

class Art {
public:
    explicit Art(const Rig& rig);
    ~Art();
    Art(const Art&)=delete;
    void resize(int w,int h);
    void draw(const Model& m,double now,bool badges,bool moving=false,int marker=-1);
    const CatOutline& catOutline() const {return outline;}
    bool present(HWND window,POINT position) const;
    void png(const fs::path& path) const;
    const unsigned* pixels() const {return static_cast<unsigned*>(bits);}
    int width=0,height=0;
private:
    struct Segment { V a,b,end; bool cubic; };
    static Segment c(double x1,double y1,double x2,double y2,double x,double y);
    static Segment l(double x,double y);
    ComPtr<ID2D1PathGeometry> path(V start,std::initializer_list<Segment> segments,bool closed=true,Contour* silhouette=nullptr);
    void fill(ID2D1Geometry* geom,unsigned color,double alpha=1);
    void stroke(ID2D1Geometry* geom,unsigned color,double thickness,double alpha=1);
    void curve(V start,V a,V b,V end,unsigned color,double thickness,double alpha=1);
    void ellipse(V center,double rx,double ry,unsigned color,double alpha=1);
    void rect(double x,double y,double w,double h,double rad,unsigned color,double alpha=1);
    ID2D1SolidColorBrush* paint(unsigned color,double alpha);
    void baseProps();
    void keycap(size_t index,double travel,double glow);
    void keyLegend(const Key& key,V center,unsigned color,double alpha);
    void torso(const Model& m);
    void face(const Model& m);
    void arm(const Model& m,int side);
    void mouse(const Model& m);
    void keyBadges(const Model& m,double now);
    void clearSurface();
    void transform(double angle,V pivot,V offset={});
    const Rig& rig;
    HDC dc=nullptr; HBITMAP dib=nullptr; HGDIOBJ previous=nullptr; void* bits=nullptr;
    ComPtr<ID2D1Factory> factory; ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush; ComPtr<ID2D1StrokeStyle> rounded;
    using Ramp=ComPtr<ID2D1LinearGradientBrush>;
    Ramp gradient(V from,V to,std::initializer_list<std::pair<float,unsigned>> colors);
    struct CapFinish {
        Ramp side;
        ComPtr<ID2D1RadialGradientBrush> dish;
        unsigned rim,ink;
    };
    struct CapProjection {
        D2D1::Matrix3x2F plane;
        float halfWidth,halfDepth;
    };
    CapFinish capFinish(unsigned sideLight,unsigned sideMid,unsigned sideDark,unsigned rim,
        unsigned dishShade,unsigned dishMid,unsigned dishLight,unsigned ink);
    std::array<CapFinish,3> finishes;
    std::vector<CapProjection> caps;
    Ramp coat,caseFinish,deckFinish;
    ComPtr<ID2D1Layer> eyeClip;
    ComPtr<IDWriteFactory> textFactory; ComPtr<IDWriteTextFormat> text,legend;
    ComPtr<ID2D1Bitmap> props,skin;
    ComPtr<ID2D1PathGeometry> eye,board,deck,mouseShape;
    Contour headContour,boardContour;
    std::array<Contour,2> earContours;
    CatOutline outline;
    double scale=1;
};
