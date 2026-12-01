#include "platform.hpp"
#include <shlobj.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

using namespace winrt::Windows::Data::Json;
namespace {
V readPoint(JsonArray a,V scale) {
    return {a.GetNumberAt(0)*scale.x,a.GetNumberAt(1)*scale.y};
}
std::string readFile(const fs::path& p) {
    std::ifstream f(p,std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f),{});
}
}
Rig Rig::load() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr,exe,MAX_PATH);
    auto overridePath=fs::path(exe).parent_path()/L"rig_anchors.json";
    std::string raw;
    if(fs::is_regular_file(overridePath)) raw=readFile(overridePath);
    else {
        auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(101),RT_RCDATA);
        if(!res) throw std::runtime_error("Missing embedded rig");
        raw.assign(static_cast<const char*>(LockResource(LoadResource(nullptr,res))),SizeofResource(nullptr,res));
    }
    auto o=JsonObject::Parse(winrt::to_hstring(raw));
    Rig r; r.index.fill(-1);
    r.size=readPoint(o.GetNamedArray(L"canvas"),{1,1});
    r.seat=readPoint(o.GetNamedArray(L"seat"),r.size);
    r.head=readPoint(o.GetNamedArray(L"head"),r.size);
    r.mouse=readPoint(o.GetNamedArray(L"mouse"),r.size);
    r.mouse.x=std::clamp(r.mouse.x,Rig::padLeft+10.,Rig::padRight-10.);
    auto pair=[&](const wchar_t* id,std::array<V,2>& dest) {
        auto a=o.GetNamedArray(id);
        for(int i=0;i<2;i++) dest[i]=readPoint(a.GetArrayAt(i),r.size);
    };
    pair(L"shoulders",r.shoulders); pair(L"resting",r.resting);
    pair(L"tucked",r.tucked); pair(L"forehead",r.forehead);
    for(auto item:o.GetNamedArray(L"keys")) {
        auto obj=item.GetObject();
        Key k{}; k.scan=unsigned(obj.GetNamedNumber(L"scan"));
        if(k.scan>=r.index.size() || r.index[k.scan]!=-1) throw std::runtime_error("Duplicate or invalid key");
        k.name=obj.GetNamedString(L"name").c_str(); k.center=readPoint(obj.GetNamedArray(L"center"),r.size);
        k.accent=obj.GetNamedBoolean(L"accent");
        k.rightPaw=obj.GetNamedBoolean(L"rightPaw",k.center.x>=r.seat.x+15);
        auto face=obj.GetNamedArray(L"face");
        for(int i=0;i<4;i++) k.face[i]=readPoint(face.GetArrayAt(i),r.size);
        r.index[k.scan]=int(r.keys.size()); r.keys.push_back(std::move(k));
    }
    return r;
}
fs::path dataDirectory() {
    PWSTR path=nullptr; check(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path));
    fs::path p=fs::path(path)/L"MaoDesk"; CoTaskMemFree(path);
    fs::create_directories(p); return p;
}
Settings Settings::read(const fs::path& directory) {
    Settings s;
    try {
        auto path=(directory.empty()?dataDirectory():directory)/L"settings.json"; if(!fs::exists(path)) return s;
        auto obj=JsonObject::Parse(winrt::to_hstring(readFile(path)));
        s.display=obj.GetNamedString(L"display",L"").c_str();
        s.located=obj.GetNamedBoolean(L"located",false); s.badges=obj.GetNamedBoolean(L"badges",false);
        s.x=unit(obj.GetNamedNumber(L"x",1)); s.y=unit(obj.GetNamedNumber(L"y",1));
        s.scale=std::clamp(obj.GetNamedNumber(L"scale",1),zoomStops.front(),zoomStops.back());
    } catch(...) {}
    return s;
}
void Settings::save(const fs::path& directory) const {
    try {
        JsonObject o;
        o.SetNamedValue(L"display",JsonValue::CreateStringValue(display));
        o.SetNamedValue(L"located",JsonValue::CreateBooleanValue(located));
        o.SetNamedValue(L"badges",JsonValue::CreateBooleanValue(badges));
        o.SetNamedValue(L"x",JsonValue::CreateNumberValue(x));
        o.SetNamedValue(L"y",JsonValue::CreateNumberValue(y));
        o.SetNamedValue(L"scale",JsonValue::CreateNumberValue(scale));
        auto final=(directory.empty()?dataDirectory():directory)/L"settings.json"; auto temp=final; temp+=L".tmp";
        std::ofstream f(temp,std::ios::binary); f<<winrt::to_string(o.Stringify()); f.close();
        if(f) MoveFileExW(temp.c_str(),final.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    } catch(...) {}
}
