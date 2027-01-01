#ifdef MKII_REDUCED
#include "RateBridge.hpp"
#else
#define MKII_REFERENCE_EXPORT
#include "Circuit_pass3.hpp"
#endif
#include <cmath>
#include <vector>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <cstdlib>
#include <algorithm>
// high tone held until the detector settles; then release to true zero
// or to a finite level 2 dB below the selected threshold-equivalent tone.
// Measured actual drive-derived gain reduction, not a generated dB ramp.
int main(int argc,char**argv){
 if(argc<5)return 1;
 double target=atof(argv[1]),tail=atof(argv[2]),fs=atof(argv[3]);const char* outfile=argv[4];
 double high=.775*std::pow(10.,12./20.)*sqrt(2.)/mkii::fullScalePeakVolts;
 double threshold=.775*std::pow(10.,12./20.-target/(20*.97)); 
 #ifdef MKII_REDUCED
 mkii::native::RateBridge s;
 constexpr int latency=mkii::native::RateBridge::latency;
#else
 mkii::native::Solver s;
 constexpr int latency=0;
#endif
 if(!s.prepare(fs))return 2;
 const int n=int(fs/1000+.5); double ratio=120,mean=0;
 // 300 ms high tone, followed by threshold calibration without resetting the RMS state.
 int sample=0;
 auto one=[&](double amp){double theta=6.283185307179586*1000*sample/fs;sample++;return s.step(amp*sin(theta),threshold,ratio,0);};
 auto settle=[&](int count){double g=0;for(int i=0;i<count;++i){one(high);if(i>=count-n*4)g+=s.gainReductionDb();}
 return g/(n*4);};
 mean=settle(int(.26*fs));
 for(int k=0;k<5&&std::abs(mean-target)>.035;++k){
  threshold*=pow(10.,(mean-target)/20.);threshold=std::clamp(threshold,.01,3.);
  mean=settle(n*8);
 }
 // 20ms additional plateau at same threshold, then step to the chosen tail.
 // Low nonzero tail is defined relative to the effective 10dB etc knee,
 // so changing depth does not silently change the distance below threshold.
 double low=tail<-80?0.:high*pow(10.,(-target/.97+tail)/20.);
 std::ofstream f(outfile,std::ios::binary);
 const double pre=.02,duration=.57;
 int periodSamples=int(fs/1000+.5);
 // Save approximately 1ms block means; runtime meter is latency-aligned.
 double g=0,r=0,c=0,lev=0,ctrl=0,vp=0;
 for(int i=0;i<int(duration*fs)+latency;++i){
  one(i<pre*fs?high:low);
  if(i<latency)continue;
  int j=i-latency;
  // Diagnostics IDs are from the generated current Deck node_map.
  g+=s.gainReductionDb();
#ifndef MKII_REDUCED
  r+=s.diagnosticNode(RMSOUT_ID);c+=s.diagnosticNode(RMSC_ID);lev+=s.levelVolts();ctrl+=s.controlVolts();vp+=s.diagnosticNode(0);
#endif
  if((j+1)%periodSamples==0){double row[]={double(j+1)/fs-pre-.5*periodSamples/fs,g/periodSamples,r/periodSamples,c/periodSamples,lev/periodSamples,ctrl/periodSamples,vp/periodSamples};f.write(reinterpret_cast<char*>(row),sizeof row);g=r=c=lev=ctrl=vp=0;}
 }
 std::cout<<std::setprecision(9)<<"{\"target_dB\":"<<target<<",\"plateau_dB\":"<<mean<<",\"threshold_Vrms\":"<<threshold<<",\"tail_relative_to_knee_dB\":"<<tail<<",\"fs\":"<<fs<<",\"failed_solves\":"<<s.failures()<<"}\n";
 return s.failures()?3:0;
}
