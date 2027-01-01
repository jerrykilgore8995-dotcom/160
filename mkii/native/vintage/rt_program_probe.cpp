// Same deterministic program fixture for reference and reduced bridge, not music.
#include "RateBridge.hpp"
#include <fstream>
#include <cstdlib>
#include <cmath>
int main(int argc,char**argv){
 if(argc!=5)return 4;
 const double ratio=atof(argv[2]),threshold=atof(argv[3]),makeup=atof(argv[4]),fs=44100;
 mkii::native::RateBridge s;
 if(!s.prepare(fs))return 2;
 std::ofstream out(argv[1],std::ios::binary);
 for(int i=0;i<int(.62*fs)+s.latency;++i){
  const double t=i/fs,pi=3.14159265358979323846;
  double env=t<.12?.035:t<.20?.22:t<.27?.07:t<.36?.46:t<.44?.12:.012;
  const double u=env*(.53*sin(2*pi*73*t)+.24*sin(2*pi*619*t)+.15*sin(2*pi*2381*t)+.08*sin(2*pi*10333*t));
  double y=s.step(u,threshold,ratio,makeup);
  if(i>=s.latency){
     double row[]={double(i-s.latency)/fs,y,s.gainReductionDb()};
     out.write((char*)row,sizeof(row));
  }
 }
 return s.failures()?3:0;
}
