// Offline reference dataset: high-rate actual connected 200/208 nodes.
// Node indices supplied from generated node_map.txt so deck revisions remain valid.
#define MKII_REFERENCE_EXPORT
#include "Circuit_pass3.hpp"
#include <fstream>
#include <iostream>
#include <cmath>
#include <vector>
#include <cstdlib>
int main(int argc,char**argv){
    if(argc<10)return 4;
    const char* file=argv[1];
    const double hz=atof(argv[2]), dbu=atof(argv[3]), threshold=atof(argv[4]), ratio=atof(argv[5]), makeup=atof(argv[6]), duration=atof(argv[7]), step=atof(argv[8]);
    std::vector<int> nodes;for(int i=9;i<argc;++i)nodes.push_back(atoi(argv[i]));
    constexpr double host=44100,fs=8*host,pi=3.14159265358979323846;
    const double pk=.775*sqrt(2.)*pow(10.,dbu/20)/mkii::fullScalePeakVolts;
    mkii::native::Solver s;if(!s.prepare(fs))return 2;
    std::ofstream out(file,std::ios::binary);
    for(int i=0;i<int(duration*fs);++i){
        double t=i/fs;
        double level=pk;
        if(step!=0&&t>=.2&&t<.35) level*=pow(10.,step/20);
        const double u=hz>0?level*sin(2*pi*hz*t):level*(.8*cos(2*pi*50*t)+.2*cos(2*pi*7000*t));
        double v=s.step(u,threshold,ratio,makeup);
        if(i%8==0){
            double row[]={t,u,v,s.gainReductionDb(),s.levelVolts(),s.controlVolts()};
            out.write((char*)row,sizeof(row));
            for(int n:nodes){double q=s.diagnosticNode(n);out.write((char*)&q,sizeof(q));}
        }
    }
    std::cerr<<"failures="<<s.failures()<<"\n";
    return s.failures()?1:0;
}
