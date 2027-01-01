#pragma once
// A synchronous realtime engine. GUI, parameter ranges and processing
// ABI are retained, no background worker, no host-block reserve.
#ifndef MKII_REDUCED
#define MKII_REDUCED 1
#endif
#include "RateBridge.hpp"
#include "../Api.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#if defined(__SSE2__)
#include <xmmintrin.h>
#endif

namespace mkii::native {
// Very small capacitor and rational-mode states eventually enter the
// subnormal range after a long silence. Flush only within the callback;
// restoring MXCSR leaves the DAW's floating-point environment intact.
class ScopedAudioFloatMode {
public:
    ScopedAudioFloatMode() noexcept {
#if defined(__SSE2__)
        saved=_mm_getcsr();_mm_setcsr(saved|0x8040u); // FTZ + DAZ
#endif
    }
    ~ScopedAudioFloatMode() noexcept {
#if defined(__SSE2__)
        _mm_setcsr(saved);
#endif
    }
private:
#if defined(__SSE2__)
    unsigned saved=0;
#endif
};
class RealtimePipeline {
public:
    static constexpr int latency=RateBridge::latency;
    bool prepare(double rate,int channels,int /*ignored hostBlock*/=512,unsigned seed=0) {
        stop();
        if(channels<1||channels>2||!std::isfinite(rate)||rate<8000)return false;
        static std::atomic<unsigned> serial{0};
        if(!seed)seed=unsigned(std::chrono::steady_clock::now().time_since_epoch().count())^(0x9e3779b9u*(1+serial.fetch_add(1,std::memory_order_relaxed)));
        for(int c=0;c<channels;++c){
            if(!voice[c].prepare(rate))return false;
            voice[c].enableCircuitNoise(seed+0x9e3779b9u*unsigned(c),noiseMask);
            dryRing[c].fill(0.f);
        }
        active=channels;return true;
    }
    void setNoiseMask(unsigned mask) noexcept {noiseMask=mask;}
    void stop() noexcept {active=0;position=0;meters={};}
    bool process(float* const* audio,int count,Controls controls,bool /*offline*/=false,bool dry=false) noexcept {
        if(active==0||count<=0)return false;
        const ScopedAudioFloatMode floatMode;
        std::array<double,2> in{},out{};
        meters={};
        for(int i=0;i<count;++i){
            for(int c=0;c<active;++c){
                const float x=audio[c][i];
                float delayed=dryRing[c][position];
                dryRing[c][position]=x;
                const double y=voice[c].step(x,controls.threshold,controls.ratio,controls.makeup);
                const float value=dry?delayed:float(y);
                audio[c][i]=value;
                meters.gainReductionDb=std::max(meters.gainReductionDb,float(voice[c].gainReductionDb()));
                meters.aboveThreshold|=voice[c].aboveThreshold();
                in[c]+=double(delayed)*delayed;out[c]+=double(value)*value;
            }
            if(++position==latency)position=0;
        }
        meters.inputMeanSquare=float(*std::max_element(in.begin(),in.end())/count);
        meters.outputMeanSquare=float(*std::max_element(out.begin(),out.end())/count);
        return failedSolves()==0;
    }
    unsigned failedSolves() const noexcept {
        unsigned n=0; for(int c=0;c<active;++c)n+=voice[c].failures();return n;
    }
    MeterReadings readMeters()const noexcept{return meters;}
    unsigned missedSamples()const noexcept{return 0;}
private:
    std::array<RateBridge,2> voice{};
    std::array<std::array<float,latency>,2>dryRing{};
    int active=0,position=0;unsigned noiseMask=ReducedCore::All;
    MeterReadings meters{};
};
}
