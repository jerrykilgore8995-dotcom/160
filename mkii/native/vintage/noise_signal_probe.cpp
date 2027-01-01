// Native 8x-rate bridge, coherent measurements at 44.1kHz host.
// 1k/100Hz: +14dBu in, limiting to approximately +4dBu.
#include "RateBridge.hpp"
#include <array>
#include <complex>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <cmath>
int main(int argc,char**argv){
    constexpr double fs=44100.,pi=3.14159265358979323846;
    const int mode=argc>1?atoi(argv[1]):0; // 0=unity IMD; 1=10dB GR IMD; 2=THD 
    const unsigned noise=argc>2?atoi(argv[2]):0;
    const double hz=argc>3?atof(argv[3]):1000.;
    const double threshold=mode==0?3.:mode==1?.1254:1.228;
    const double ratio=mode==2?120:4;
    const double dbu=mode==2?14:0;
    const double pk=.775*sqrt(2.)*pow(10.,dbu/20)/mkii::fullScalePeakVolts;
    mkii::native::RateBridge s;if(!s.prepare(fs))return 2;
    if(noise)s.enableCircuitNoise(160208u,noise);
    constexpr int warm=8820,n=4410,side=12,delay=mkii::native::RateBridge::latency;
    std::array<std::complex<double>,2*side+1> h{};
    std::array<std::complex<double>,21> k{};
    double gr=0;
    for(int i=0;i<warm+n+delay;++i){
       double t=i/fs;
       double input=mode==2?pk*sin(2*pi*hz*t):pk*(.8*cos(2*pi*50*t)+.2*cos(2*pi*7000*t));
       double y=s.step(input,threshold,ratio,0);
       if(!std::isfinite(y))return 3;
       if(i>=warm+delay){
           const double time=(i-delay)/fs;
           gr+=s.gainReductionDb()/n;
           if(mode==2){
               for(int j=1;j<=20&&j*hz<fs/2;++j)k[j]+=y*std::polar(2./n,-2*pi*j*hz*time);
           } else for(int j=-side;j<=side;++j)h[j+side]+=y*std::polar(2./n,-2*pi*(7000+50*j)*time);
       }
    }
    std::cout<<std::setprecision(9)<<"{\"mode\":"<<mode<<",\"noise_mask\":"<<noise<<",\"GR_dB\":"<<gr;
    if(mode==2) {
        double thd=0;for(int i=2;i<=20;++i) thd+=std::norm(k[i]/k[1]);
        double output=.7071067811865475*std::abs(k[1])*mkii::fullScalePeakVolts;
        std::cout<<",\"hz\":"<<hz<<",\"output_dBu\":"<<20*log10(output/.775)<<",\"K2_pct\":"<<100*std::abs(k[2]/k[1])<<",\"K3_pct\":"<<100*std::abs(k[3]/k[1])<<",\"THD_pct\":"<<100*sqrt(thd);
    } else {
        double rss=0,am=0,arith=0;
        for(int j=1;j<=side;++j) {
            auto a=h[side+j]/h[side],b=h[side-j]/h[side];
            rss+=std::norm(a)+std::norm(b);am+=std::norm(a+std::conj(b));arith+=std::abs(a)+std::abs(b);
        }
        std::cout<<",\"AM_IMD_pct\":"<<100*sqrt(am)<<",\"sideband_RSS_pct\":"<<100*sqrt(rss)<<",\"sideband_abs_sum_pct\":"<<100*arith;
    }
    std::cout<<",\"failed_solves\":"<<s.failures()<<"}\n";
    return s.failures()?1:0;
}
