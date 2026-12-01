#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include "model.hpp"

using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
inline double clockSeconds() {
    static const double frequency=[](){LARGE_INTEGER n;QueryPerformanceFrequency(&n);return double(n.QuadPart);}();
    LARGE_INTEGER t;QueryPerformanceCounter(&t); return t.QuadPart/frequency;
}
inline void check(HRESULT hr) { if(FAILED(hr)) throw std::runtime_error("Windows graphics or data operation failed"); }
fs::path dataDirectory();
inline constexpr std::array<double,9> zoomStops={.50,.65,.78,.90,1.,1.15,1.32,1.50,1.65};
struct Settings {
    std::wstring display;
    double x=1,y=1,scale=1;
    bool located=false,badges=false;
    static Settings read(const fs::path& directory={});
    void save(const fs::path& directory={}) const;
};
