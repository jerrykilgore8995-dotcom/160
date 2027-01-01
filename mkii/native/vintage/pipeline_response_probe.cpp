#include "../Pipeline.hpp"
#include <array>
#include <complex>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <cstdlib>

// Verify that the existing host latency still aligns actual, noisy runtime
// samples after the 128-sample rate-conversion delay is absorbed internally.
int main(int argc,char** argv){
    constexpr double fs=44100.,pi=3.14159265358979323846;
    const double hz=argc>1?std::atof(argv[1]):20000.;
    const double pk=.775*std::sqrt(2.)*std::pow(10.,4./20)/mkii::fullScalePeakVolts;
    constexpr int delay=512,warm=2205,n=882,block=512,frames=4096;
    mkii::native::Pipeline p;
    if(!p.prepare(fs,1,delay))return 2;
    std::array<float,block> a{};float* channels[]={a.data()};
    mkii::native::Controls c{.2f,1.f,0.f};
    std::complex<double> z=0;
    for(int i=0;i<frames;i+=block){
        for(int j=0;j<block;++j)a[j]=static_cast<float>(pk*std::sin(2*pi*hz*(i+j)/fs));
        if(!p.process(channels,block,c,true))return 3;
        for(int j=0;j<block;++j){
            const int time=i+j-delay;
            if(i+j<delay && a[j]!=0)return 4;
            if(time>=warm && time<warm+n){
                if(!std::isfinite(a[j]))return 5;
                z+=double(a[j])*std::polar(2./n,-2*pi*hz*time/fs);
            }
        }
    }
    const double gain=20*std::log10(std::abs(z)/pk);
    const double phase=std::arg(z*std::complex<double>(0,1))*180/pi;
    std::cout<<std::setprecision(12)<<"{\"hz\":"<<hz<<",\"host_rate\":"<<fs
       <<",\"declared_test_latency_samples\":"<<delay<<",\"gain_dB\":"<<gain
       <<",\"phase_deg\":"<<phase<<",\"failed_solves\":"<<p.failedSolves()<<",\"underrun_samples\":"<<p.missedSamples()<<"}\n";
    return p.failedSolves()||p.missedSamples()||!std::isfinite(gain);
}
