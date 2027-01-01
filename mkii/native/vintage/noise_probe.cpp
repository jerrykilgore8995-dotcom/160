#define MKII_REFERENCE_EXPORT
#include "RateBridge.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <cstdlib>
int main(int argc,char**argv){
    if(argc<3)return 4;
    const int mode=std::atoi(argv[1]);
    if(mode==0){
        const double makeup=argc>3?std::atof(argv[3]):0.;
        mkii::native::Solver s;
        if(!s.prepare(44100.))return 2;
        for(int i=0;i<8820;++i)s.step(0,.2,1,makeup);
        if(s.failures())return 3;
        std::ofstream noise(std::string(argv[2])+".csv");
        noise<<std::setprecision(17);
        s.exportNoiseSources(noise);
        std::ofstream out(argv[2],std::ios::binary);
        s.exportContinuousLinearization(out,makeup);
        return out&&noise?0:5;
    }
    const int n=argc>3?std::atoi(argv[3]):44100;
    const double makeup=argc>4?std::atof(argv[4]):0;
    mkii::native::RateBridge s;
    if(!s.prepare(44100.))return 2;
    // Settle before enabling the independently seeded physical sources.
    for(int i=0;i<2205;++i)s.step(0,.2,1,makeup);
    s.enableCircuitNoise(160208u,mode);
    std::ofstream out(argv[2],std::ios::binary);
    for(int i=0;i<n+2205;++i){
        const double y=s.step(0,.2,1,makeup)*mkii::fullScalePeakVolts;
        if(i>=2205)out.write(reinterpret_cast<const char*>(&y),sizeof(y));
    }
    std::cerr<<"failed_solves="<<s.failures()<<"\n";
    return s.failures()?1:0;
}
