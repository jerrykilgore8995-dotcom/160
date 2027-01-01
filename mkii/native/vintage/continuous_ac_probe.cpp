// Small-signal reference of the physical native deck, independent of BDF2.
// Python reads the raw MNA stamps and solves the continuous G+jwC system.
#define MKII_REFERENCE_EXPORT
#include "Circuit_pass3.hpp"
#include <fstream>
int main(int argc,char**argv){
    if(argc!=2)return 4;
    mkii::native::Solver s;
    if(!s.prepare(44100.))return 2;
    for(int i=0;i<8820;++i)s.step(0,.2,1,0);
    if(s.failures())return 3;
    std::ofstream out(argv[1],std::ios::binary);
    s.exportContinuousLinearization(out);
    return out?0:5;
}
