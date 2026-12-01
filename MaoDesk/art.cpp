#include "art.hpp"
#include <wincodec.h>

namespace {
auto pt(V p) {return D2D1::Point2F(float(p.x),float(p.y));}
V artPoint(double x,double y) {return {35.+.26*x,-3.+.26*y};}
unsigned mixColor(unsigned from,unsigned to,double t) {
    auto channel=[&](int shift) {
        const double a=(from>>shift)&255,b=(to>>shift)&255;
        return unsigned(std::lround(a+(b-a)*t))<<shift;
    };
    return channel(16)|channel(8)|channel(0);
}
struct Cubic {
    V start,a,b,end;
    V point(double t) const {
        const double s=1.-t;
        return start*(s*s*s)+a*(3*s*s*t)+b*(3*s*t*t)+end*(t*t*t);
    }
    V tangent(double t) const {
        const double s=1.-t;
        return (a-start)*(3*s*s)+(b-a)*(6*s*t)+(end-b)*(3*t*t);
    }
};
Cubic chestEdge(const Model& m) {
    return {m.fromBody(artPoint(425,404)),m.fromBody(artPoint(432,465)),
        m.fromBody(artPoint(392,516)),m.fromBody(artPoint(373,572))};
}
ComPtr<ID2D1Bitmap> loadSkin(ID2D1RenderTarget* target) {
    auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(103),RT_RCDATA);
    if(!res) throw std::runtime_error("Missing B character atlas");
    auto data=static_cast<BYTE*>(LockResource(LoadResource(nullptr,res)));
    ComPtr<IWICImagingFactory> wic;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
    ComPtr<IWICStream> stream;check(wic->CreateStream(&stream));
    check(stream->InitializeFromMemory(data,SizeofResource(nullptr,res)));
    ComPtr<IWICBitmapDecoder> decoder;check(wic->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder));
    ComPtr<IWICBitmapFrameDecode> frame;check(decoder->GetFrame(0,&frame));
    ComPtr<IWICFormatConverter> pixels;check(wic->CreateFormatConverter(&pixels));
    check(pixels->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    ComPtr<ID2D1Bitmap> bitmap;
    auto format=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
    check(target->CreateBitmapFromWicBitmap(pixels.Get(),&format,&bitmap));
    return bitmap;
}
}
Art::Segment Art::c(double x1,double y1,double x2,double y2,double x,double y) {
    return {{x1,y1},{x2,y2},{x,y},true};
}
Art::Segment Art::l(double x,double y) {return {{},{},{x,y},false};}
Art::Ramp Art::gradient(V from,V to,std::initializer_list<std::pair<float,unsigned>> colors) {
    std::vector<D2D1_GRADIENT_STOP> stops;
    for(auto [position,color]:colors) stops.push_back({position,D2D1::ColorF(color)});
    ComPtr<ID2D1GradientStopCollection> collection;
    check(target->CreateGradientStopCollection(stops.data(),UINT(stops.size()),&collection));
    Ramp ramp;
    check(target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pt(from),pt(to)),collection.Get(),&ramp));
    return ramp;
}
Art::CapFinish Art::capFinish(unsigned sideLight,unsigned sideMid,unsigned sideDark,unsigned rim,
    unsigned dishShade,unsigned dishMid,unsigned dishLight,unsigned ink) {
    CapFinish finish;
    finish.side=gradient({0,0},{0,1},{{0.f,sideLight},{.66f,sideMid},{1.f,sideDark}});
    D2D1_GRADIENT_STOP stops[]={{0.f,D2D1::ColorF(dishShade)},{.57f,D2D1::ColorF(dishMid)},
        {1.f,D2D1::ColorF(dishLight)}};
    ComPtr<ID2D1GradientStopCollection> collection;
    check(target->CreateGradientStopCollection(stops,UINT(std::size(stops)),&collection));
    check(target->CreateRadialGradientBrush(
        D2D1::RadialGradientBrushProperties(pt({}),pt({}),1.f,1.f),collection.Get(),&finish.dish));
    finish.rim=rim;finish.ink=ink;
    return finish;
}
ComPtr<ID2D1PathGeometry> Art::path(V start,std::initializer_list<Segment> seg,bool closed,Contour* silhouette) {
    ComPtr<ID2D1PathGeometry> p; check(factory->CreatePathGeometry(&p));
    ComPtr<ID2D1GeometrySink> s; check(p->Open(&s)); s->BeginFigure(pt(start),D2D1_FIGURE_BEGIN_FILLED);
    if(silhouette) silhouette->begin(start);
    for(auto& e:seg){
        if(e.cubic) {
            s->AddBezier({pt(e.a),pt(e.b),pt(e.end)});
            if(silhouette) for(int i=1;i<=8;i++){
                double t=i/8.,u=1-t;
                silhouette->add(start*(u*u*u)+e.a*(3*t*u*u)+e.b*(3*t*t*u)+e.end*(t*t*t));
            }
        }else{
            s->AddLine(pt(e.end));if(silhouette) silhouette->add(e.end);
        }
        start=e.end;
    }
    s->EndFigure(closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN); check(s->Close()); return p;
}
Art::Art(const Rig& r):rig(r) {
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
    auto format=D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED);
    auto rp=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,format,96,96);
    check(factory->CreateDCRenderTarget(&rp,&target)); check(target->CreateSolidColorBrush(D2D1::ColorF(0u),&brush));
    auto style=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,
        D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
    check(factory->CreateStrokeStyle(style,nullptr,0,&rounded));
    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
          reinterpret_cast<IUnknown**>(textFactory.GetAddressOf())));
    check(textFactory->CreateTextFormat(L"Consolas",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,
          DWRITE_FONT_STRETCH_NORMAL,10.5f,L"en-us",&text));
    text->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); text->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    check(textFactory->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,
          DWRITE_FONT_STRETCH_NORMAL,5.6f,L"en-us",&legend));
    legend->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);legend->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    legend->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    check(target->CreateLayer(&eyeClip));
    coat=gradient({142,116},{215,243},{{0.f,0x111010},{.6f,0x100f0f},{1.f,0x141213}});
    caseFinish=gradient({192,250},{190,311},{{0.f,0x383b39},{.83f,0x333533},{1.f,0x272827}});
    deckFinish=gradient({190,251},{187,306},{{0.f,0xa29f94},{1.f,0x8e8b80}});
    finishes[0]=capFinish(0xe3dfd2,0xcac5b8,0x999486,0xfffbee,0xd9d6ca,0xeeeade,0xfbf8ee,0x635f55);
    finishes[1]=capFinish(0xeab653,0xdb9a28,0xa56a19,0xffdf85,0xe8a326,0xfac044,0xffcf59,0x68491a);
    finishes[2]=capFinish(0xafe664,0x8bc33f,0x638f31,0xd9ff91,0x9ad541,0xb3ed57,0xc8f874,0x35531b);
    auto mark=[](Contour& dest,std::initializer_list<V> points) {
        for(V p:points) {V q=artPoint(p.x,p.y);if(!dest.count) dest.begin(q);else dest.add(q);}
    };
    mark(headContour,{{398,300},{404,271},{421,231},{445,202},{478,174},{519,154},{548,150},{581,146},
        {609,145},{644,149},{678,157},{714,177},{741,200},{763,225},{781,270},{786,305},{784,340},
        {771,378},{757,404},{740,416},{705,432},{671,441},{629,445},{591,446},{550,445},{510,441},
        {477,432},{442,416},{425,405},{417,386},{404,358},{398,332}});
    mark(earContours[0],{{423,232},{422,183},{430,139},{441,111},{457,88},{474,80},{490,85},
        {508,104},{531,139},{546,166},{506,182},{463,207}});
    mark(earContours[1],{{642,166},{658,139},{680,110},{700,89},{718,81},{734,87},{749,109},
        {761,150},{766,190},{765,232},{726,206},{683,181}});
    outline.head=&headContour;outline.ears=&earContours;outline.earRoots={artPoint(485,207),artPoint(704,207)};
    eye=path({-14.1,0},{c(-14,-7.5,-8.4,-12.6,-.2,-12.6),c(8.5,-12.6,14.1,-6.9,14.1,-.1),
        c(14.1,7.3,8.5,12.8,0,12.8),c(-8.5,12.8,-14.1,7.6,-14.1,0)});
    mouseShape=path({0,-18.7},{c(10,-19.4,16.8,-12.6,17.1,-3),c(17.5,8.9,12.7,18.3,2.8,19.4),
        c(-8.8,20.6,-16.9,13.4,-17.1,2.2),c(-17.8,-9.1,-12.3,-18,0,-18.7)});
    board=path({106,249},{c(107,247,109,247,112,247),l(308,257),c(311,257,313,259,314,262),
        l(326,306),c(328,312,326,314,321,314),l(98,303),c(94,303,92,300,93,296),
        l(102,255),c(103,252,104,250,106,249)},true,&boardContour);
    outline.board=&boardContour;outline.seat=r.seat;
    deck=path({109,249},{l(308,259),l(320,310),l(99,298)});
    caps.reserve(r.keys.size());
    for(const auto& k:r.keys) {
        const auto& p=k.face;
        const V across=((p[1]-p[0])+(p[2]-p[3]))*.5,forward=((p[3]-p[0])+(p[2]-p[1]))*.5;
        const double w=std::max(.01,length(across)),d=std::max(.01,length(forward));
        caps.push_back({D2D1::Matrix3x2F(float(across.x/w),float(across.y/w),float(forward.x/d),
            float(forward.y/d),float(k.center.x),float(k.center.y)),float(w*.5),float(d*.5)});
    }
}
Art::~Art(){clearSurface();}
void Art::clearSurface() {
    if(dc && previous) SelectObject(dc,previous);
    if(dib) DeleteObject(dib);
    if(dc) DeleteDC(dc);
    previous=nullptr;dib=nullptr;dc=nullptr;bits=nullptr;props.Reset();
}
void Art::resize(int w,int h) {
    if(width==w && height==h && dib) return;
    clearSurface(); width=w;height=h;scale=double(w)/rig.size.x;
    BITMAPINFO b{};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=w;
    b.bmiHeader.biHeight=-h;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;b.bmiHeader.biCompression=BI_RGB;
    dc=CreateCompatibleDC(nullptr);dib=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!dc || !dib) throw std::runtime_error("Could not allocate transparent surface");
    previous=SelectObject(dc,dib); RECT region{0,0,w,h};check(target->BindDC(dc,&region));
    if(!skin) skin=loadSkin(target.Get());
    target->BeginDraw();target->SetTransform(D2D1::Matrix3x2F::Scale(float(scale),float(scale)));
    target->Clear(D2D1::ColorF(0,0,0,0));baseProps();check(target->EndDraw());
    auto bp=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
    check(target->CreateBitmap(D2D1::SizeU(w,h),bits,w*4,bp,&props));
}
ID2D1SolidColorBrush* Art::paint(unsigned color,double alpha) {
    brush->SetColor(D2D1::ColorF(color,float(unit(alpha))));return brush.Get();
}
void Art::fill(ID2D1Geometry* g,unsigned col,double a){target->FillGeometry(g,paint(col,a));}
void Art::stroke(ID2D1Geometry* g,unsigned col,double w,double a){target->DrawGeometry(g,paint(col,a),float(w),rounded.Get());}
void Art::ellipse(V p,double rx,double ry,unsigned col,double a){
    if(rx>0 && ry>0) target->FillEllipse(D2D1::Ellipse(pt(p),float(rx),float(ry)),paint(col,a));
}
void Art::rect(double x,double y,double w,double h,double rad,unsigned col,double a){
    target->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(float(x),float(y),float(x+w),float(y+h)),float(rad),float(rad)),paint(col,a));
}
void Art::curve(V start,V a,V b,V end,unsigned col,double w,double alpha){
    auto shape=path(start,{c(a.x,a.y,b.x,b.y,end.x,end.y)},false);stroke(shape.Get(),col,w,alpha);
}
void Art::transform(double angle,V pivot,V offset) {
    target->SetTransform(D2D1::Matrix3x2F::Rotation(float(angle),pt(pivot))*
        D2D1::Matrix3x2F::Translation(float(offset.x),float(offset.y))*
        D2D1::Matrix3x2F::Scale(float(scale),float(scale)));
}
void Art::keyLegend(const Key& key,V p,unsigned color,double alpha) {
    if(key.name.size()!=1 && !key.accent) return;
    const bool facesCat=key.scan==0x01 || key.scan==0x1c;
    D2D1::Matrix3x2F previousTransform;
    if(facesCat) {
        target->GetTransform(&previousTransform);
        target->SetTransform(D2D1::Matrix3x2F::Rotation(180.f,pt(p))*previousTransform);
    }
    target->DrawTextW(key.name.data(),UINT(key.name.size()),legend.Get(),
        D2D1::RectF(float(p.x-12),float(p.y-4.3),float(p.x+12),float(p.y+4.6)),paint(color,alpha),
        D2D1_DRAW_TEXT_OPTIONS_NO_SNAP);
    if(facesCat) target->SetTransform(previousTransform);
}
void Art::keycap(size_t index,double travel,double glow) {
    const auto& key=rig.keys[index];
    const auto& cap=caps[index];
    const float w=cap.halfWidth,d=cap.halfDepth;
    const float inset=std::min({1.f,w*.24f,d*.32f});
    const float drop=1.46f*inset*float(travel);
    target->SetTransform(cap.plane*D2D1::Matrix3x2F::Scale(float(scale),float(scale)));
    auto roundedBox=[&](float left,float top,float right,float bottom,float radius) {
        return D2D1::RoundedRect(D2D1::RectF(left,top,right,bottom),radius*inset,radius*inset*.82f);
    };
    const auto socket=roundedBox(-w,-d,w,d,1.55f);
    const auto skirt=roundedBox(-w+.18f*inset,-d+.08f*inset+drop,w-.21f*inset,d-.17f*inset,1.45f);
    const auto lip=roundedBox(-w+.63f*inset,-d+.10f*inset+drop,w-.91f*inset,d-2.08f*inset+drop,1.34f);
    const auto dish=roundedBox(lip.rect.left+.44f*inset,lip.rect.top+.39f*inset,
        lip.rect.right-.36f*inset,lip.rect.bottom-.22f*inset,1.04f);
    const auto& base=finishes[key.accent?1:0];
    const auto& lit=finishes[2];
    auto sidePass=[&](const CapFinish& finish,float opacity) {
        finish.side->SetStartPoint(D2D1::Point2F(-inset,lip.rect.bottom-inset));
        finish.side->SetEndPoint(D2D1::Point2F(0.f,skirt.rect.bottom));
        finish.side->SetOpacity(opacity);
        target->FillRoundedRectangle(skirt,finish.side.Get());
    };
    auto dishPass=[&](const CapFinish& finish,float opacity) {
        // The upper-left inner slope falls into shade; the opposite rim catches the light.
        const float height=dish.rect.bottom-dish.rect.top;
        finish.dish->SetCenter(D2D1::Point2F(-w*.22f,dish.rect.top+height*.13f));
        finish.dish->SetRadiusX(w*1.10f);
        finish.dish->SetRadiusY(height*.99f);
        finish.dish->SetOpacity(opacity);
        target->FillRoundedRectangle(dish,finish.dish.Get());
    };
    target->FillRoundedRectangle(socket,paint(0x69685f,1.));
    if(glow<1.) sidePass(base,1.f);
    if(glow>0.) sidePass(lit,float(glow));
    target->FillRoundedRectangle(lip,paint(mixColor(base.rim,lit.rim,glow),1.));
    if(glow<1.) dishPass(base,1.f);
    if(glow>0.) dishPass(lit,float(glow));
    const V faceCenter={(lip.rect.left+lip.rect.right)*.5,(lip.rect.top+lip.rect.bottom)*.5};
    keyLegend(key,faceCenter,mixColor(base.ink,lit.ink,glow),key.accent?.92:.58+.32*glow);
}
void Art::baseProps() {
    target->FillGeometry(board.Get(),caseFinish.Get());
    target->FillGeometry(deck.Get(),deckFinish.Get());
    target->DrawLine(pt({100,299.6}),pt({319.8,310.8}),paint(0xa6aaa0,.58),.85f,rounded.Get());
    for(size_t i=0;i<caps.size();i++) keycap(i,0.,0.);
    transform(0,{});
}
void Art::face(const Model& m) {
    const auto headWorld=D2D1::Matrix3x2F::Rotation(float(m.lean),pt(rig.seat))*
        D2D1::Matrix3x2F::Translation(float(m.headOffset.x),float(m.headOffset.y))*
        D2D1::Matrix3x2F::Scale(float(scale),float(scale));
    auto layer=[&](V dest,double w,double h,float x,float y,double opacity=1.) {
        target->DrawBitmap(skin.Get(),D2D1::RectF(float(dest.x),float(dest.y),float(dest.x+.26*w),float(dest.y+.26*h)),
            float(opacity),D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(x,y,x+float(w),y+float(h)));
    };
    for(int i=0;i<2;i++) {
        target->SetTransform(D2D1::Matrix3x2F::Rotation(float(m.earAngles[i]),pt(outline.earRoots[i]))*headWorld);
        layer(artPoint(i?612:388,67),i?184:190,219,420,i?224.f:0.f);
    }
    target->SetTransform(headWorld);
    layer(artPoint(386,70),410,382,0,0);
    const double open=1-m.closure;
    for(int i=0;i<2;i++) {
        const V center=artPoint(i?674:515,269);
        const auto eyeWorld=D2D1::Matrix3x2F::Translation(float(center.x),float(center.y))*headWorld;
        const auto lids=D2D1::Matrix3x2F::Scale(1,float(open))*D2D1::Matrix3x2F::Translation(0,float((1-open)*1.6));
        if(open>.025) {
            target->SetTransform(lids*eyeWorld);
            layer({-15.6,-13.78},116,106,i?124.f:0.f,396,float(ease(open/.26)));
            target->SetTransform(eyeWorld);
            target->PushLayer(D2D1::LayerParameters(D2D1::RectF(-15,-13,15,13),eye.Get(),
                D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,lids,float(ease(open/.26))),eyeClip.Get());
            ellipse({m.gaze.x*9.25,m.gaze.y*4.55},3.55,8.55,0x111110);
            target->PopLayer();
        }
        target->SetTransform(eyeWorld);
        if(open<.32) {
            double smile=ease(1-open/.32);
            curve({-11.7,2.6},{-6.5,2.7-6.*smile},{6.7,2.4-6.*smile},{11.7,2.1},0xd8f652,1.55,smile);
        }
    }
}
void Art::torso(const Model& m) {
    auto bodyPoint=[&](double x,double y){return m.fromBody(artPoint(x,y));};
    auto bend=[&](double ax,double ay,double bx,double by,double x,double y) {
        return Segment{bodyPoint(ax,ay),bodyPoint(bx,by),bodyPoint(x,y),true};
    };
    // The seated outline runs heel to heel through a shallow belly arc.
    const Cubic chest=chestEdge(m);
    auto shape=path(chest.start,{
        {chest.a,chest.b,chest.end,true},bend(351,637,332,706,341,780),
        bend(347,830,369,873,392,903),bend(399,912,399,918,396,929),
        bend(388,959,406,981,433,981),bend(457,981,470,955,496,955),
        bend(520,955,548,966,588,966),bend(628,966,656,955,680,955),
        bend(706,955,718,981,743,981),bend(769,981,787,958,778,929),
        bend(774,916,776,910,783,901),bend(803,875,822,834,830,792),
        bend(846,708,823,619,799,560),bend(779,511,749,460,757,405),
        bend(693,382,487,382,425,404)
    },true,&outline.body);
    target->FillGeometry(shape.Get(),coat.Get());
}
void Art::arm(const Model& m,int side){
    V sh=m.fromBody(rig.shoulders[side]), tip=m.paws[side].point;
    // Track the keyboard contact at the leading edge of the rounded pad.
    const V reach=tip-sh;
    const double padDepth=std::hypot(7.*reach.y,11.7*reach.x)/std::max(1.,length(reach));
    tip.y-=(padDepth+1.)*m.paws[side].keyLanding;
    const V axis=tip-sh;
    const double dist=std::max(1.,length(axis));
    const V u=axis*(1/dist),n={-u.y,u.x};
    const double bend=(side?-1.:1.)*std::clamp(12.-(dist-52)*.15,1.5,12.);
    const V elbow=sh+axis*.47+n*bend, wrist=tip-u*12;
    const Cubic inner={sh-n*14,elbow-n*13,wrist-u*11-n*10,wrist-n*9.6};
    V root=sh+n*14, outerElbow=elbow+n*15, outerWrist=wrist-u*10+n*9.6;
    V rootCap=root-u*13;
    const double sleeve=side?0.:m.mousePawWeight*ease((rig.resting[0].x-tip.x-14.)/48.);
    if(sleeve>.0001) {
        // As the paw leaves the chest, the outer sleeve shares the chest's position and tangent.
        const Cubic chest=chestEdge(m);
        const V socket=chest.point(.58), tangent=chest.tangent(.58);
        const V wristEdge=wrist+n*9.8;
        const double drop=std::max(1.,wristEdge.y-socket.y);
        auto blend=[sleeve](V from,V to){return from+(to-from)*sleeve;};
        root=blend(root,socket);
        outerElbow=blend(outerElbow,socket+tangent*(drop*.31/std::max(1.,tangent.y)));
        outerWrist=blend(outerWrist,wristEdge-u*(drop*.33));
        rootCap=blend(rootCap,socket+V{15.,1.});
    }
    auto bez=[](V a,V b,V e){return c(a.x,a.y,b.x,b.y,e.x,e.y);};
    auto silhouette=path(root,{
        bez(outerElbow,outerWrist,wrist+n*9.8),
        bez(wrist+u*4+n*9.8,tip-u*3+n*12.,tip+n*11.7),
        bez(tip+u*6+n*11.5,tip+u*7.0+n*5,tip+u*7.0),
        bez(tip+u*7.0-n*6,tip+u*5.-n*11.1,tip-n*11.4),
        bez(tip-u*4-n*11.3,wrist+u*3-n*9.3,inner.end),
        bez(inner.b,inner.a,inner.start),
        bez(inner.start-u*13,rootCap,root)},true,&outline.paws[side]);
    // Sample the same coat at the shoulder so the moving cap blends into the chest.
    target->FillGeometry(silhouette.Get(),coat.Get());
    auto edge=[&](double sign,double opacity) {
        const V offset=n*sign;
        V a=sh+offset*13,b=elbow+offset*(sign>0?14.:12.),d=wrist+offset*9.1;
        V c0=wrist-u*11+offset*9.;
        // Start partway down the sleeve; the seam tapers into the shoulder.
        double t=side?.46:.60;
        auto mix=[&](V x,V y){return x+(y-x)*t;};
        V ab=mix(a,b),bc=mix(b,c0),cd=mix(c0,d),one=mix(ab,bc),two=mix(bc,cd);
        V start=mix(one,two);
        auto seam=path(start,{bez(two,cd,d),bez(cd+offset*1.4,two+offset*.9,start)});
        fill(seam.Get(),0x797575,opacity);
    };
    if(sleeve<.999) edge(1,(.48+.30*m.reachBlend)*(1.-sleeve));
    if(side) edge(-1,.39+.32*m.reachBlend);
    if(sleeve>.01 && outline.body.contains(inner.start) && !outline.body.contains(inner.end)) {
        // The short inner fold ends exactly where the foreleg clears the rib cage.
        double inside=0.,outside=1.;
        for(int i=0;i<8;i++) {
            double mid=(inside+outside)*.5;
            if(outline.body.contains(inner.point(mid))) inside=mid; else outside=mid;
        }
        const double speed=std::max(1.,length(inner.tangent(inside)));
        const double span=std::min(inside,12./speed);
        const V begin=inner.point(inside-span),mid=inner.point(inside-span*.5),end=inner.point(inside);
        auto crease=path(begin,{bez(mid,mid,end),bez(mid+n*2.,mid+n*1.7,begin)});
        fill(crease.Get(),0x797575,.65*sleeve*ease((1.-inside)*speed/12.));
    }
}
void Art::mouse(const Model& m) {
    V center=m.mouseSurfaceCenter();
    const auto world=D2D1::Matrix3x2F::Rotation(float(m.mouseRotation()))*
        D2D1::Matrix3x2F::Translation(float(center.x),float(center.y))*
        D2D1::Matrix3x2F::Scale(float(scale),float(scale));
    target->SetTransform(world);
    fill(mouseShape.Get(),0xf5f1e6);
    fill(mouseShape.Get(),0xc6e979,m.mousePressure*.93);
    stroke(mouseShape.Get(),0x1c1a18,1.15);
    rect(-1.55,2.4,3.1,9.8,1.5,0xf2ad11);
}
void Art::keyBadges(const Model& m,double now) {
    std::array<int,5> latest;latest.fill(-1);
    for(size_t i=0;i<m.keys.size();i++) if(m.keys[i].order && m.keys[i].badge(now)>.01) {
        int insert=int(i);
        for(auto& k:latest) if(insert>=0 && (k<0 || m.keys[insert].order>m.keys[k].order)) std::swap(k,insert);
    }
    std::array<V,5> prior{}; int count=0;
    for(auto index:latest) {
        if(index<0) break;
        const auto& k=rig.keys[index]; double a=m.keys[index].badge(now);
        V p={k.center.x, k.center.y-37-2*ease((now-m.keys[index].contact)/.09)};
        for(int j=0;j<count;j++) if(std::abs(p.x-prior[j].x)<34 && std::abs(p.y-prior[j].y)<15) p.y=prior[j].y-16;
        prior[count++]=p; double w=std::max(19.,double(k.name.size())*6.4+10);
        rect(p.x-w/2,p.y-7,w,16,4.5,0x35383c,a*.70);
        rect(p.x-w/2+.7,p.y-7.6,w-1.4,15.3,4,0xf7f6ed,a*.98);
        target->DrawTextW(k.name.c_str(),UINT(k.name.size()),text.Get(),D2D1::RectF(float(p.x-w/2),float(p.y-8),float(p.x+w/2),float(p.y+8)),
            paint(0x2b3134,a));
    }
}
void Art::draw(const Model& m,double now,bool badges,bool moving,int marker) {
    target->BeginDraw();transform(0,{});
    outline.lean=m.lean;outline.headOffset=m.headOffset;outline.earAngles=m.earAngles;
    target->Clear(D2D1::ColorF(0,0,0,0));
    if(moving) {
        rect(5,6,374,306,12,0x23312e,.19);
        target->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(5,6,379,312),12,12),paint(0xafdb87,.85),1.4f);
    }
    const double flick=m.tail;
    auto tailShape=path({238,205},{c(250,204,258,208,265,201),c(272,193,273,182+flick,285,174+flick),
        c(293,168+flick,304,167+flick,310,170+flick),c(317,174+flick,316,184+flick,309,186+flick),
        c(303,188+flick,296,186+flick,290,195+flick),c(284,206,282,217,270,221),
        c(261,225,249,225,237,224),c(232,221,231,210,238,205)},true,&outline.tail);
    fill(tailShape.Get(),0x151414);
    torso(m);
    target->DrawBitmap(props.Get(),D2D1::RectF(0,0,float(rig.size.x),float(rig.size.y)));
    for(size_t i=0;i<m.keys.size();i++) if(m.keys[i].order) {
        const double glow=m.keys[i].glow(now),travel=m.keys[i].travel(now);
        if(glow>.005 || travel>.005) keycap(i,travel,glow);
    }
    mouse(m);
    transform(0,{});arm(m,0);arm(m,1);
    face(m);transform(0,{});
    if(badges) keyBadges(m,now);
    if(marker>=0) rect(2,2,11,11,0,marker?0x22ec99:0xdc3878);
    check(target->EndDraw());
}
bool Art::present(HWND hwnd,POINT position) const {
    POINT src{};SIZE sz{width,height};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    return UpdateLayeredWindow(hwnd,nullptr,&position,&sz,dc,&src,0,&blend,ULW_ALPHA)!=FALSE;
}
void Art::png(const fs::path& out) const {
    ComPtr<IWICImagingFactory> fac;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&fac)));
    ComPtr<IWICStream> stream;check(fac->CreateStream(&stream));check(stream->InitializeFromFilename(out.c_str(),GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> enc;check(fac->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc));check(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;check(enc->CreateNewFrame(&frame,nullptr));check(frame->Initialize(nullptr));
    check(frame->SetSize(width,height));WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;check(frame->SetPixelFormat(&fmt));
    ComPtr<IWICBitmap> image;check(fac->CreateBitmapFromMemory(width,height,GUID_WICPixelFormat32bppPBGRA,width*4,width*height*4,
         static_cast<BYTE*>(bits),&image));
    check(frame->WriteSource(image.Get(),nullptr));check(frame->Commit());check(enc->Commit());
}
