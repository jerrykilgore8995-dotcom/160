#include "RealtimePipeline.hpp"
#include <new>
namespace {
using mkii::native::Api;using mkii::native::Controls;using mkii::native::RealtimePipeline;
RealtimePipeline& engine(void* p){return *static_cast<RealtimePipeline*>(p);}
const Api runtime{
    mkii::native::apiVersion,RealtimePipeline::latency,
    []()->void*{try{return new RealtimePipeline;}catch(...){return nullptr;}},
    [](void*p){delete static_cast<RealtimePipeline*>(p);},
    [](void*p,double fs,int channels,int block)->int{try{return engine(p).prepare(fs,channels,block);}catch(...){engine(p).stop();return 0;}},
    [](void*p){engine(p).stop();},
    [](void*p,float* const* audio,int n,const Controls*c,int offline,int dry)->int{return engine(p).process(audio,n,*c,offline!=0,dry!=0);},
    [](void*p){return engine(p).failedSolves();},
    [](void*p,mkii::native::MeterReadings*m){*m=engine(p).readMeters();}
};
}
#ifdef _WIN32
extern "C" __declspec(dllexport) const mkii::native::Api* mkii_native_api(){return &runtime;}
#else
extern "C" const mkii::native::Api* mkii_native_api(){return &runtime;}
#endif
