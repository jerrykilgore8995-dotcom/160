#pragma once

#ifdef MKII_REDUCED
#include "ReducedCore.hpp"
#if defined(__AVX2__)
#include <immintrin.h>
#endif
#else
#include "Circuit_pass3.hpp"
#endif
#include "../Api.hpp"
#include <array>
#include <cmath>

namespace mkii::native {
#ifdef MKII_REDUCED
using BridgeCore = ReducedCore;
#else
using BridgeCore = Solver;
#endif

// CIRCUIT time-step conversion, not output response correction. The legacy
// BDF2 integrator at the host grid has a real (dissipative) differentiation
// error near Nyquist. Keep its stiff stability, but integrate on an 8x grid.
// Both reconstruction and anti-alias filters are linear phase; the pipeline
// absorbs their exact 128-host-sample group delay in its existing reserve.
class RateBridge {
public:
    static constexpr int factor=8, inputRadius=48, outputRadius=80;
    static constexpr int latency=inputRadius+outputRadius;
    static constexpr int inputSize=128, outputSize=2048, meterSize=128;
    static_assert(inputSize>2*inputRadius && outputSize>2*outputRadius*factor);
    static_assert(meterSize>outputRadius);

    bool prepare(double rate){
        if(!(rate>0) || !std::isfinite(rate))return false;
        input.fill(0); output.fill(0); controls.fill(Controls{});
        meter.fill(0); comparator.fill(false);
#ifdef MKII_REDUCED
        noiseGains.fill(1.);noiseInputs.fill(0.);
#endif
        head=outHead=meterHead=0;
        gr=0; above=false;
        // Kaiser-windowed sinc, normalized independently per fractional
        // input phase. Reconstruction cutoff is exactly host Nyquist.
        for(int p=0;p<factor;++p){
            auto& phase=interpolation[p];double sum=0;
            for(int k=-inputRadius;k<=inputRadius;++k){
                const double distance=k-double(p)/factor;
                phase[inputRadius-k]=lowpass(distance,.5,inputRadius,10.5);
                sum+=phase[inputRadius-k];
            }
            for(double& a:phase)a/=sum;
        }
        // Reference design at 44.1kHz: pass through 20kHz, reject from
        // 22.05kHz, cutoff midpoint 21.025kHz. Scale with host rate.
        const double cutoff=21025./44100.;double sum=0;
        for(int i=0;i<static_cast<int>(decimation.size());++i){
            const double distance=double(i-outputRadius*factor)/factor;
            decimation[i]=lowpass(distance,cutoff,outputRadius,10.5);
            sum+=decimation[i];
        }
        for(double& a:decimation)a/=sum;
        return core.prepare(rate*factor);
    }

    double step(double sample,double threshold,double ratio,double makeup){
        input[head]=sample;
#ifdef MKII_REDUCED
        input[head+inputSize]=sample;
#endif
        controls[head]={static_cast<float>(threshold),static_cast<float>(ratio),static_cast<float>(makeup)};
        const auto& c=controls[(head-inputRadius)&(inputSize-1)];
        double result=0;
        for(int p=0;p<factor;++p){
            double u=0;
            if(p==0)u=input[(head-inputRadius)&(inputSize-1)];
            else {
#ifdef MKII_REDUCED
                u=dotReverse(interpolation[p].data(),input.data()+head+inputSize,2*inputRadius+1);
#else
                for(int k=0;k<=2*inputRadius;++k)u+=interpolation[p][k]*input[(head-k)&(inputSize-1)];
#endif
            }
            const double y=core.step(u,c.threshold,c.ratio,c.makeup);
            output[outHead]=y;
#ifdef MKII_REDUCED
            output[outHead+outputSize]=y;
#endif
            // At phase 0 the symmetric decimator output corresponds to
            // input time n-inputRadius-outputRadius, without fractional delay.
            if(p==0){
#ifdef MKII_REDUCED
                result=dotReverse(decimation.data(),output.data()+outHead+outputSize,int(decimation.size()));
#else
                for(int k=0;k<static_cast<int>(decimation.size());++k)
                    result+=decimation[k]*output[(outHead-k)&(outputSize-1)];
#endif
                meter[meterHead]=core.gainReductionDb();
#ifdef MKII_REDUCED
                noiseGains[meterHead]=core.noiseGain();
                noiseInputs[meterHead]=core.noiseInput();
                const unsigned ni=(meterHead-outputRadius)&(meterSize-1);
                // The output-equivalent summed noise spectrum is nearly flat
                // over 20Hz-20kHz. Sample at the host rate after decimation,
                // retaining the matched gain and source-voltage dependency.
                result+=core.outputNoise(noiseGains[ni],noiseInputs[ni]);
#endif
                comparator[meterHead]=core.aboveThreshold();
                gr=meter[(meterHead-outputRadius)&(meterSize-1)];
                above=comparator[(meterHead-outputRadius)&(meterSize-1)];
                meterHead=(meterHead+1)&(meterSize-1);
            }
            outHead=(outHead+1)&(outputSize-1);
        }
        head=(head+1)&(inputSize-1);
        return result;
    }
    void enableResistorNoise(unsigned seed){core.enableResistorNoise(seed);}
    void enableCircuitNoise(unsigned seed,unsigned mask=BridgeCore::All){core.enableCircuitNoise(seed,mask);}
    unsigned failures()const{return core.failures();}
    double gainReductionDb()const{return gr;}
    bool aboveThreshold()const{return above;}

    // Diagnostic coefficient access for reproducible rate-converter tests.
    const auto& inputCoefficients()const{return interpolation;}
    const auto& outputCoefficients()const{return decimation;}
private:
#ifdef MKII_REDUCED
    // Four independent accumulators let the compiler vectorize while
    // retaining double precision. Duplicated rings avoid modulo per tap.
    static double dotReverse(const double* h,const double* x,int n) noexcept {
#if defined(__AVX2__)
        // AVX2 is guaranteed by the x86-64-v3 runtime target (Ryzen 8745HS).
        // Two independent accumulators, full double precision.
        __m256d a=_mm256_setzero_pd(),b=a;
        int i=0;
        for(;i+7<n;i+=8){
            const __m256d x0=_mm256_permute4x64_pd(_mm256_loadu_pd(x-i-3),0x1b);
            const __m256d x1=_mm256_permute4x64_pd(_mm256_loadu_pd(x-i-7),0x1b);
#if defined(__FMA__)
            a=_mm256_fmadd_pd(_mm256_loadu_pd(h+i),x0,a);
            b=_mm256_fmadd_pd(_mm256_loadu_pd(h+i+4),x1,b);
#else
            a=_mm256_add_pd(a,_mm256_mul_pd(_mm256_loadu_pd(h+i),x0));
            b=_mm256_add_pd(b,_mm256_mul_pd(_mm256_loadu_pd(h+i+4),x1));
#endif
        }
        alignas(32) double v[4];_mm256_store_pd(v,_mm256_add_pd(a,b));
        double result=(v[0]+v[1])+(v[2]+v[3]);
        for(;i<n;++i)result+=h[i]*x[-i];
        return result;
#else
        double a=0,b=0,c=0,d=0;int i=0;
        for(;i+3<n;i+=4){a+=h[i]*x[-i];b+=h[i+1]*x[-i-1];c+=h[i+2]*x[-i-2];d+=h[i+3]*x[-i-3];}
        double result=(a+b)+(c+d);
        for(;i<n;++i)result+=h[i]*x[-i];
        return result;
#endif
    }
    static constexpr int ringMultiplier=2;
#else
    static constexpr int ringMultiplier=1;
#endif
    static constexpr double pi=3.14159265358979323846;
    static double i0(double x){
        double result=1,term=1;
        for(int k=1;k<=32;++k){term*=x*x/(4.*k*k);result+=term;if(term<result*1e-17)break;}
        return result;
    }
    static double lowpass(double x,double cutoff,int radius,double beta){
        if(std::abs(x)>radius)return 0;
        const double arg=2*pi*cutoff*x;
        const double sinc=std::abs(arg)<1e-12?1:std::sin(arg)/arg;
        const double t=x/radius;
        return 2*cutoff*sinc*i0(beta*std::sqrt(std::max(0.,1-t*t)))/i0(beta);
    }
    BridgeCore core;
    std::array<std::array<double,2*inputRadius+1>,factor> interpolation{};
    std::array<double,2*outputRadius*factor+1> decimation{};
    std::array<double,inputSize*ringMultiplier> input{};
    std::array<Controls,inputSize> controls{};
    std::array<double,outputSize*ringMultiplier> output{};
    std::array<double,meterSize> meter{};
#ifdef MKII_REDUCED
    std::array<double,meterSize> noiseGains{},noiseInputs{};
#endif
    std::array<bool,meterSize> comparator{};
    unsigned head=0,outHead=0,meterHead=0;
    double gr=0;bool above=false;
};

}
