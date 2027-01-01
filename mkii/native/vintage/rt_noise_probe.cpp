#include "RealtimePipeline.hpp"
#include <fstream>
#include <cstdlib>
#include <array>
int main(int argc,char**argv){
 if(argc<4)return 4;
 mkii::native::RealtimePipeline p;p.setNoiseMask(unsigned(atoi(argv[1])));
 if(!p.prepare(44100,1,512,160208))return 2;
 const float makeup=float(atof(argv[2]));
 std::ofstream out(argv[3],std::ios::binary);
 std::array<float,512>a{};float* ch[]={a.data()};
 for(int i=0;i<184;++i){
   a.fill(0.f);if(!p.process(ch,512,{.2f,1.f,makeup}))return 3;
   if(i>=8) for(float y:a){double v=y*mkii::fullScalePeakVolts;out.write((char*)&v,sizeof(v));}
 }
}
