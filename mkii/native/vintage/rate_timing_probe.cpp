// Full output-envelope timing, exact host alignment of 8x circuit bridge.
#include "RateBridge.hpp"
#include <cmath>
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <vector>
#include <array>
int main(int argc,char**argv){
 constexpr double fs=44100,pi=3.14159265358979323846,threshold=.1;
 const double db=atof(argv[1]),base=threshold*sqrt(2.)/mkii::fullScalePeakVolts,high=base*pow(10.,db/20);
 constexpr int start=200,stop=350,end=700;
 mkii::native::RateBridge s;if(!s.prepare(fs))return 2;
 constexpr int delay=mkii::native::RateBridge::latency;
 std::vector<double> g; std::array<std::array<double,4>,3> m{};
 auto finish=[&](double pk){
   for(int k=0;k<3;++k){double n=m[k][k];for(int j=k;j<4;++j)m[k][j]/=n;for(int i=0;i<3;++i)if(i!=k){double f=m[i][k];for(int j=k;j<4;++j)m[i][j]-=f*m[k][j];}}
   g.push_back(-20*log10(hypot(m[0][3],m[1][3])/pk));m={};
 };
 int cycle=0;
 for(int i=0;i<int(end*fs/1000)+delay;++i){
   int inputCycle=int(i*1000/fs);
   double inputAng=2*pi*1000*i/fs,inputPk=inputCycle>=start&&inputCycle<stop?high:base;
   double y=s.step(inputPk*sin(inputAng),threshold,120,0);
   if(!std::isfinite(y))return 3;
   if(i<delay)continue;
   int j=i-delay,c=int(j*1000/fs);
   if(c!=cycle){finish(cycle>=start&&cycle<stop?high:base);cycle=c;}
   double ang=2*pi*1000*j/fs;
   double v[3]={sin(ang),cos(ang),1};
   for(int j=0;j<3;++j){for(int k=0;k<3;++k)m[j][k]+=v[j]*v[k];m[j][3]+=v[j]*y;}
 }
 finish(base);
 auto avg=[&](int a,int b){double y=0;for(int j=a;j<b;++j)y+=g[j];return y/(b-a);};
 double lo=avg(start-30,start),hi=avg(stop-20,stop),target=lo+.63*(hi-lo),atk=-1;
 for(int i=start;i<stop;++i)if(g[i]>=target){if(i==start)atk=.5;else atk=i-start-.5+(target-g[i-1])/(g[i]-g[i-1]);break;}
 double sx=0,sy=0,sxx=0,sxy=0,n=0;
 for(int i=stop;i<end;++i)if(g[i]<hi-.2*(hi-lo)&&g[i]>hi-.7*(hi-lo)){double x=(i+.5-stop)/1000.;sx+=x;sy+=g[i];sxx+=x*x;sxy+=x*g[i];n++;}
 double release=n>4?-(n*sxy-sx*sy)/(n*sxx-sx*sx):-1;
 std::cout<<std::setprecision(9)<<"{\"input_step_dB\":"<<db<<",\"threshold_Vrms\":"<<threshold<<",\"ratio\":120,\"low_atten_dB\":"<<lo<<",\"high_atten_dB\":"<<hi<<",\"GR_delta_dB\":"<<hi-lo<<",\"attack_ms\":"<<atk<<",\"central_release_dB_per_s\":"<<release<<",\"failed_solves\":"<<s.failures()<<"}\n";
}
