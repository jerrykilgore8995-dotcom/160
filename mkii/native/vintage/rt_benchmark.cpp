#include "RealtimePipeline.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <array>
#include <vector>
#include <algorithm>
#ifndef _WIN32
#include <time.h>
static double threadMs(){timespec t{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return 1000.*t.tv_sec+1e-6*t.tv_nsec;}
#endif
int main(){
 constexpr int fs=44100,n=512,blocks=1024;constexpr double pi=3.14159265358979323846;
 mkii::native::RealtimePipeline p;
 if(!p.prepare(fs,2,n,160208))return 2;
 std::array<float,n>a{},b{};float* data[]={a.data(),b.data()};
 std::vector<double> ms;ms.reserve(blocks);double maxCpu=0;
 for(int block=0;block<blocks;++block){
   for(int i=0;i<n;++i){
     const int j=block*n+i;double t=double(j)/fs;
     double envelope=block%40<10?.8:.15;
     a[i]=float(envelope*(.57*sin(2*pi*77*t)+.19*sin(2*pi*593*t)+.11*sin(2*pi*3241*t)+.08*sin(2*pi*6771*t)+.05*sin(2*pi*12949*t)));
     b[i]=float(a[i]*.8+.07*sin(2*pi*977*t));
     if(block>=640)a[i]=b[i]=0.f; // >4 seconds of silence after stress
   }
   mkii::native::Controls c{float(.08+.1*(block%31)/31.),float(1+(block%7)*4),float((block%9)-4)};
   #ifndef _WIN32
   const double cpuStart=threadMs();
#endif
   auto begin=std::chrono::steady_clock::now();
   if(!p.process(data,n,c,false))return 3;
   auto end=std::chrono::steady_clock::now();
#ifndef _WIN32
   maxCpu=std::max(maxCpu,threadMs()-cpuStart);
#endif
   for(auto x:a)if(!std::isfinite(x))return 4;
   for(auto x:b)if(!std::isfinite(x))return 4;
   ms.push_back(std::chrono::duration<double,std::milli>(end-begin).count());
 }
 double total=0;for(double v:ms)total+=v;std::sort(ms.begin(),ms.end());
 const double deadline=1000.*n/fs;
 std::cout<<std::setprecision(9)<<"{\"host_Hz\":"<<fs<<",\"channels\":2,\"block\":"<<n<<",\"blocks\":"<<blocks<<",\"silence_blocks\":"<<(blocks-640)<<",\"average_ms\":"<<total/blocks<<",\"p99_ms\":"<<ms[int(.99*blocks)]<<",\"max_ms\":"<<ms.back()<<",\"max_thread_cpu_ms\":"<<maxCpu<<",\"deadline_ms\":"<<deadline<<",\"blocks_over_deadline\":"<<std::count_if(ms.begin(),ms.end(),[&](double v){return v>=deadline;})<<",\"latency_samples\":"<<p.latency<<",\"latency_ms\":"<<1000.*p.latency/fs<<",\"failed_solves\":"<<p.failedSolves()<<"}\n";
 return ms[int(.99*blocks)]>=deadline||p.failedSolves()?5:0;
}
