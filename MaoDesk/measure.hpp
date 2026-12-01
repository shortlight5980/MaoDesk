#pragma once
#include "platform.hpp"
#include <deque>
#include <iomanip>
#include <numeric>

class Latency {
public:
    void received(double at) {
        if(pending.size()<100) pending.push_back(at);
    }
    void submitted(double at) {
        for(double t:pending) {
            if(samples.size()==100) samples.pop_front();
            samples.push_back(std::max(0.,(at-t)*1000));
        }
        pending.clear();
    }
    void clearPending() {pending.clear();}
    std::vector<double> values() const {return {samples.begin(),samples.end()};}
    static double percentile(std::vector<double> values,double p) {
        if(values.empty()) return 0;
        std::sort(values.begin(),values.end());
        return values[size_t(std::ceil(p*values.size()))-1];
    }
    void exportCsv(const fs::path& file) const {
        std::ofstream out(file,std::ios::binary);
        if(!out) throw std::runtime_error("Cannot write diagnostics");
        auto v=values();out<<std::fixed<<std::setprecision(3)<<"sample,receive_to_layer_submit_ms\n";
        for(size_t i=0;i<v.size();i++) out<<i+1<<','<<v[i]<<'\n';
        out<<"P50,"<<percentile(v,.5)<<"\nP95,"<<percentile(v,.95)<<'\n';
        out.flush(); if(!out) throw std::runtime_error("Diagnostics write failed");
    }
private:
    std::deque<double> samples;
    std::vector<double> pending;
};
