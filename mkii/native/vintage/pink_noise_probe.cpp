// Standalone component-source test. No circuit or output gain fitting.
#include "Circuit_pass3.hpp"
#include <fstream>
#include <random>
int main(int argc,char**argv){
    if(argc!=2)return 4;
    constexpr double fs=352800.;
    mkii::native::PinkNoise p;
    std::mt19937_64 rng(160208u);
    std::normal_distribution<double> gaussian;
    auto n=[&]{return gaussian(rng);};
    p.prepare(fs,n);
    std::ofstream out(argv[1],std::ios::binary);
    for(int i=0;i<int(fs*12);++i){
        const double x=p.next(n);
        out.write(reinterpret_cast<const char*>(&x),sizeof(x));
    }
}
