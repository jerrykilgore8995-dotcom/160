#define MKII_REFERENCE_EXPORT
#include "RateBridge.hpp"
#include <iostream>
#include <iomanip>
#include <complex>
#include <cstdlib>
int main(int argc,char**argv) {
    const double fs=atof(argv[1]),hz=atof(argv[2]),threshold=atof(argv[3]),ratio=atof(argv[4]),dbu=atof(argv[5]);
    const double duration=argc>6?atof(argv[6]):.4;
    constexpr double pi=3.14159265358979323846;
    const double pk=.775*sqrt(2.)*pow(10.,dbu/20)/mkii::fullScalePeakVolts;
    mkii::native::BridgeCore s;if(!s.prepare(fs))return 2;
    std::complex<double> z=0;double lev=0,ctrl=0,gr=0;int n=0;
    for(int i=0;i<round(fs*duration);++i){
        const double theta=2*pi*hz*i/fs;
        double y=s.step(pk*sin(theta),threshold,ratio,0);
        if(i>=round(fs*(duration-.1))) {
            z+=y*std::polar(1.,-theta);gr+=s.gainReductionDb();++n;
#ifndef MKII_REDUCED
            lev+=s.levelVolts();ctrl+=s.controlVolts();
#endif
        }
    }
    std::cout<<std::setprecision(12)<<ratio<<" "<<dbu<<" "<<20*log10(2*abs(z)/n*mkii::fullScalePeakVolts/(.775*sqrt(2.)))<<" "<<gr/n<<" "<<lev/n<<" "<<ctrl/n<<" "<<s.failures()<<"\n";
    return s.failures()?1:0;
}
