#include "RateBridge.hpp"
#include <chrono>
#include <complex>
#include <cstdlib>
#include <iomanip>
#include <iostream>

// A 44.1kHz host sinusoid, continuous-circuit fine-step reference, and
// actual reconstructed/anti-aliased host output. Remove only the exact
// 128-sample converter time shift when computing phase.
int main(int argc,char**argv){
    constexpr double fs=44100.,pi=3.14159265358979323846;
    const double hz=argc>1?std::atof(argv[1]):1000.;
    const double dbu=argc>2?std::atof(argv[2]):4.;
    const int ref=argc>3?std::atoi(argv[3]):0;
    const double ratio=argc>4?std::atof(argv[4]):1.;
    if(hz<=0 || hz>20000 || ref<0)return 4;
    const double pk=.775*std::sqrt(2.)*std::pow(10.,dbu/20)/mkii::fullScalePeakVolts;
    const int warm=hz<=100?8820:2205, n=hz<=100?4410:882;
    const int factor=ref?ref:1,delay=ref?0:mkii::native::RateBridge::latency;
    const int total=(warm+n+delay)*factor;
    mkii::native::RateBridge bridge;
    mkii::native::BridgeCore core;
    if(ref?!core.prepare(fs*ref):!bridge.prepare(fs))return 2;
    if(std::abs(hz*n/fs-std::round(hz*n/fs))>1e-8)return 4;
    std::complex<double> z=0,k2=0,k3=0;double gr=0;
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<total;++i){
        const double theta=2*pi*hz*i/(fs*factor);
        const double u=pk*std::sin(theta);
        const double y=ref?core.step(u,.2,ratio,0):bridge.step(u,.2,ratio,0);
        if(!std::isfinite(y))return 3;
        if(i>=(warm+delay)*factor){
            const double aligned=theta-2*pi*hz*delay/fs;
            z+=y*std::polar(2./(n*factor),-aligned);
            if(hz*2<fs/2)k2+=y*std::polar(2./(n*factor),-2*aligned);
            if(hz*3<fs/2)k3+=y*std::polar(2./(n*factor),-3*aligned);
            gr+=(ref?core.gainReductionDb():bridge.gainReductionDb())/(n*factor);
        }
    }
    const double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    const auto fail=ref?core.failures():bridge.failures();
    std::cout<<std::setprecision(12)<<"{\"host_Hz\":"<<fs<<",\"internal_factor\":"<<(ref?ref:mkii::native::RateBridge::factor)
        <<",\"actual_rate_bridge\":"<<(ref?"false":"true")<<",\"hz\":"<<hz<<",\"input_dBu\":"<<dbu<<",\"ratio\":"<<ratio
        <<",\"gain_dB\":"<<20*std::log10(std::abs(z)/pk)<<",\"phase_deg\":"<<std::arg(z*std::complex<double>(0,1))*180/pi
        <<",\"K2_pct\":"<<100*std::abs(k2)/std::abs(z)<<",\"K3_pct\":"<<100*std::abs(k3)/std::abs(z)
        <<",\"GR_dB\":"<<gr<<",\"failed_solves\":"<<fail<<",\"seconds\":"<<sec<<"}\n";
    return fail?1:0;
}
