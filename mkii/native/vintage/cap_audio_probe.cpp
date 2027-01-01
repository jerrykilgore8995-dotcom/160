// Coherent before/after circuit comparison, no noise or post-output filters.
#include "Circuit_pass3.hpp"
#include <array>
#include <complex>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <cmath>
int main(int argc,char** argv){
    constexpr double rate=44100.,pi=3.14159265358979323846;
    const double hz=argc>1?std::atof(argv[1]):1000.;
    const double dbu=argc>2?std::atof(argv[2]):4.;
    const double ratio=argc>3?std::atof(argv[3]):1.;
    const double threshold=argc>4?std::atof(argv[4]):.2;
    const int warm=argc>5?std::atoi(argv[5]):13230;
    constexpr int n=8820;
    if(hz<=0 || hz>=rate/2 || warm<0 || std::abs(hz*n/rate-std::round(hz*n/rate))>1e-8)return 4;
    const double pk=.775*std::sqrt(2.)*std::pow(10.,dbu/20)/mkii::fullScalePeakVolts;
    const int harmonics=std::min(20,int((rate/2-.01)/hz));
    mkii::native::Solver s;
    if(!s.prepare(rate))return 2;
    std::array<std::complex<double>,21> h{};
    double dc=0,gr=0;
    auto t0=std::chrono::steady_clock::now();
    for(int i=0;i<warm+n;++i){
        double th=2*pi*hz*i/rate;
        const double y=s.step(pk*std::sin(th),threshold,ratio,0.);
        if(!std::isfinite(y))return 3;
        if(i>=warm){dc+=y/n;gr+=s.gainReductionDb()/n;for(int k=1;k<=harmonics;++k)h[k]+=y*std::polar(2./n,-k*th);}
    }
    const double fundamental=std::abs(h[1]);
    double sum=0;for(int k=2;k<=harmonics;++k)sum+=std::norm(h[k]);
    auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
    std::cout<<std::setprecision(10)<<"{\"hz\":"<<hz<<",\"input_dBu\":"<<dbu<<",\"ratio\":"<<ratio<<",\"threshold_Vrms\":"<<threshold
        <<",\"gain_dB\":"<<20*std::log10(fundamental/pk)<<",\"phase_deg\":"<<std::arg(h[1]*std::complex<double>(0.,1.))*180/pi
        <<",\"THD_pct\":"<<100*std::sqrt(sum)/fundamental<<",\"harmonics_below_nyquist\":"<<harmonics
        <<",\"K2_pct\":"<<100*std::abs(h[2])/fundamental<<",\"K3_pct\":"<<(harmonics>=3?100*std::abs(h[3])/fundamental:0.)
        <<",\"DC_V\":"<<dc*mkii::fullScalePeakVolts<<",\"GR_dB\":"<<gr<<",\"failed_solves\":"<<s.failures()
        <<",\"realtime_factor\":"<<elapsed*rate/(warm+n)<<"}\n";
    return s.failures()?1:0;
}
