#include "../Pipeline.hpp"
#include <array>
#include <cmath>
#include <iostream>
int main(){
    mkii::native::Pipeline p;
    if(!p.prepare(44100,1,512)){std::cerr<<"prepare failed\n";return 1;}
    std::array<float,512> a{};
    float* channels[]={a.data()};
    mkii::native::Controls c{.2f,4.f,0.f};
    double energy=0;
    for(int b=0;b<8;++b){
        for(int i=0;i<512;++i)a[i]=.1259f*std::sin(2*3.141592653589793*1000*(512*b+i)/44100.);
        if(!p.process(channels,512,c,true))return 2;
        for(float v:a){if(!std::isfinite(v))return 3;energy+=v*v;}
    }
    auto failed=p.failedSolves();
    std::cout<<"pipeline offline RMS="<<std::sqrt(energy/(7*512))<<" failed solves="<<failed<<"\n";
    return failed||energy==0;
}
