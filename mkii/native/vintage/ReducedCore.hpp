#pragma once
#include "../../Wire.hpp"
#include "ReducedLinear.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>

namespace mkii::native {
// Stable rational modes from the physical MNA circuit. Real conjugate
// mode pairs and the same BDF2 recurrence as the reference engine.
template<std::size_t N> class RationalBank {
    struct State {double ar=0,ai=0,br=0,bi=0,cr=0,ci=0,zr=0,zi=0,prevR=0,prevI=0,mult=1;};
    std::array<State,N> modes{};
    double direct=0;
public:
    void prepare(const reduced::Mode (&src)[N],double d,double fs) {
        direct=d;
        for(std::size_t i=0;i<N;++i){
            const auto& m=src[i]; auto& s=modes[i];s={};
            const double a=1.5*fs-m.pr,b=-m.pi,den=a*a+b*b;
            const double dr=a/den,di=-b/den;
            s.ar=2*fs*dr;s.ai=2*fs*di;
            s.br=-.5*fs*dr;s.bi=-.5*fs*di;
            s.cr=m.rr*dr-m.ri*di;s.ci=m.rr*di+m.ri*dr;
            s.mult=m.pi==0?1.:2.;
        }
    }
    double step(double x) noexcept {
        double y=direct*x;
        for(auto& s:modes){
            if(s.mult==1.){
                const double u=s.ar*s.zr+s.br*s.prevR+s.cr*x;
                s.prevR=s.zr;s.zr=u;y+=u;continue;
            }
            const double u=s.ar*s.zr-s.ai*s.zi+s.br*s.prevR-s.bi*s.prevI+s.cr*x;
            const double v=s.ai*s.zr+s.ar*s.zi+s.bi*s.prevR+s.br*s.prevI+s.ci*x;
            s.prevR=s.zr;s.prevI=s.zi;s.zr=u;s.zi=v;y+=s.mult*u;
        }
        return y;
    }
};

// Multirate relaxation bank projected from the reference resistor excess
// current sources: one-sided 1/f PSD, stationary variance ln(f2/f1).
class ReducedPink {
    struct Mode {double z=0,a=0,sigma=0;unsigned stride=1,left=1;};
    std::array<Mode,14> m{};double sum=0;
public:
    template<class G> void prepare(double fs,G&& normal) {
        sum=0;
        for(unsigned i=0;i<m.size();++i){
            const double fc=.03162277660168379*std::exp(1.151292546497023*i);
            auto& b=m[i];b.stride=std::max(1u,unsigned(fs/(32*fc)));b.left=b.stride;
            b.a=std::exp(-6.283185307179586*fc*b.stride/fs);
            const double var=i==12?1.184:i==13?1.42:1.151292546497023;
            b.sigma=std::sqrt(-std::expm1(-12.566370614359172*fc*b.stride/fs)*var);
            b.z=std::sqrt(var)*normal();sum+=b.z;
        }
    }
    template<class G> double next(G&& normal){
        for(auto& b:m)if(--b.left==0){const double v=b.a*b.z+b.sigma*normal();sum+=v-b.z;b.z=v;b.left=b.stride;}
        return sum;
    }
};
class ReducedCore {
public:
    enum Noise : unsigned {Johnson=1,Excess=2,Junction=4,Supply=8,All=15};
    bool prepare(double rate) {
        if(!std::isfinite(rate)||rate<8000)return false;
        fs=rate;pre.prepare(reduced::audio_pre,reduced::audio_pre_direct,fs);
        detect.prepare(reduced::detector_pre,reduced::detector_pre_direct,fs);
        post.prepare(reduced::audio_post,reduced::audio_post_direct,fs);
        // Reduced 208 state, fitted to actual log-output trajectory from
        // all three reference step traces. No step-dependent rate constants.
        // Factory-selected C15: main capacitance +1.4%, ESR and dielectric
        // resistance scaled to the same tantalum profile. The physical
        // 200/208 MNA measured release time scales by this same factor.
        // Preserve square-law target feedback and finite charge headroom.
        constexpr double c15Selection=1.014;
        ap=-std::expm1(-1/(fs*.0350323548*c15Selection));
        fastA=-std::expm1(-1545.7153/fs);fastB=-std::expm1(-76266.2585/fs);
        shelf1=shelf2=offShelf=0.;offA=-std::expm1(-440./fs);initialized=false; qPrev=cPrev=qDerLP=cDerLP=0;derAlpha=-std::expm1(-2*3.141592653589793*18000/fs);coeffClock=0;
        power=.00000967498901;gr=0;above=false;failure=0;
        lastThreshold=-1;lastRatio=-1;lastMakeup=999;
        noiseMask=0;phase=0;priorX=0;lastGain=1;return true;
    }
    double step(double input,double threshold,double ratio,double makeup) noexcept {
        if(threshold!=lastThreshold){
            lastThreshold=threshold;thresholdLevel=-.012299-.006*20*std::log10(std::max(1e-6,threshold)/1.228);
        }
        if(ratio!=lastRatio){lastRatio=ratio;ratioSlope=165.*std::clamp(1-1/std::max(1.,ratio),0.,1.);}
        if(makeup!=lastMakeup){lastMakeup=makeup;makeupGain=std::pow(10.,makeup/20.);}
        double x=pre.step(std::clamp(input,-4.,4.));
        double side=detect.step(input)*mkii::fullScalePeakVolts;
        const double target=5.1934947184*side*side+.00000967498901;
        const double chargeLimited=target>power?1/(1+.004*std::sqrt(target/std::max(power,1e-15))):1.;
        power+=ap*chargeLimited*(target-power);
        const double rawLevel=-.0259469031*std::log(std::max(1e-20,power));
        if(!initialized){shelf1=shelf2=offShelf=rawLevel;initialized=true;}
        shelf1+=fastA*(rawLevel-shelf1);shelf2+=fastB*(rawLevel-shelf2);
        const double rippleCorrection=.11596614*(rawLevel-shelf1)-.5*(rawLevel-shelf2);
        const double level=rawLevel+std::clamp(rippleCorrection,-.0002,.0002);
        above=level<thresholdLevel;
        offShelf+=offA*(level-offShelf);
        const double b=.145+.086*ratioSlope/165.;
        // Measured finite off-state slope of the comparator/rectifier.
        const double offRipple=-3.55*(ratioSlope/123.75)*(level-offShelf);
        const double d=ratioSlope*(thresholdLevel-level);
        const double signedGR=ratioSlope==0?-.145:std::max(-b+std::clamp(offRipple,-.015,.015),d);
        gr=std::max(0.,signedGR);
        const double g=ratioSlope==0?makeupGain:makeupGain*std::exp(-.1151292546497023*.996*(signedGR+.145));
        if((coeffClock++&15u)==0){
            const double dbu=(.01208-rawLevel)/.005974;
            // Amplitude-dependent residuals of actual 200/driver sine traces.
            // Parallel static/derivative Hammerstein basis, not a fixed THD dial.
            constexpr double points[]={-18.,-8.,4.,12.,18.};
            constexpr double a2[]={.000260,.000459,.000288,-.000159,-.000605};
            constexpr double d2[]={-4.60e-8,-7.81e-8,-6.58e-8,-3.96e-8,-2.70e-8};
            constexpr double a3[]={.00345,-.000280,-.000920,-.000400,-.000150};
            constexpr double d3[]={-3.35e-7,-3.74e-7,4.33e-7,1.51e-7,2.08e-8};
            auto interp=[&](const double* c){int i=0;while(i<3&&dbu>points[i+1])++i;const double t=std::clamp((dbu-points[i])/(points[i+1]-points[i]),0.,1.);return c[i]+t*(c[i+1]-c[i]);};
            k2=interp(a2)+.000315*gr;
            dK2=interp(d2);
            k3=interp(a3);
            dK3=interp(d3);
        }
        const double q=x*x,c=q*x;
        const double qd=fs*(q-qPrev),cd=fs*(c-cPrev);
        qDerLP+=derAlpha*(qd-qDerLP);cDerLP+=derAlpha*(cd-cDerLP);
        const double nonlinear=k2*q+dK2*(qd+.12*(qd-qDerLP))+k3*c+dK3*(cd+.18*(cd-cDerLP));
        qPrev=q;cPrev=c;
        const double v=g*(x+nonlinear);
        double y=post.step(v)-.00298/mkii::fullScalePeakVolts;
        priorX=input;lastGain=g;
        if(!std::isfinite(y)){++failure;return 0.;}
        return std::clamp(y,-1.30,1.30);
    }
    void enableResistorNoise(unsigned seed){enableCircuitNoise(seed,Johnson);}
    void enableCircuitNoise(unsigned seed,unsigned mask=All){noiseMask=mask;rng.seed(seed);gaussian.reset();phase=0;
        if(mask&Excess)pink.prepare(fs/8.,[&]{return gaussian(rng);});
        if(mask&Supply){
            constexpr double re[]={2.289556,5.243564,2.513672,-1.271406,-2.005219,-.668826,-.030422,.079522,.704787,.918208};
            constexpr double im[]={7.707855,1.061560,-3.147888,-2.686661,-.065386,.947106,.588907,.613002,.519266,-.416799};
            for(unsigned i=0;i<ripple.size();++i){
                double sum=0;for(int k=0;k<10;++k){const double a=6.283185307179586*(k+1)*i/ripple.size();sum+=re[k]*std::cos(a)-im[k]*std::sin(a);}
                ripple[i]=sum*1e-6/mkii::fullScalePeakVolts;
            }
        }}
    double noiseGain()const noexcept{return lastGain;}
    double noiseInput()const noexcept{return priorX;}
    double outputNoise(double gain,double input) noexcept {return noiseMask?noise(gain,input):0.;}
    unsigned failures()const{return failure;}
    double gainReductionDb()const{return gr;}
    bool aboveThreshold()const{return above;}
private:
    double noise(double g,double input) noexcept {
        // Gain-dependent integrated MNA group PSD (uV^2 over 20Hz-20kHz).
        // Johnson, junction and regulated-reference white projections sum
        // as independent powers; excess noise retains the 1/f law.
        // The exact circuit's noise PSD is near white (within 3% amplitude)
        // in these dominant first two groups across the audio band.
        double variance=0;
        if(noiseMask&Johnson)variance+=205.98262159+800.46257758*g+207.16681828*g*g;
        if(noiseMask&Junction)variance+=660.72761794+5439.66306778*g+618.7392682*g*g;
        if(noiseMask&Supply)variance+=std::max(0.,.00020242-.00101719*g+.01185832*g*g);
        double out=std::sqrt(std::max(0.,variance)*(fs/8.)/40000.)*1e-6/mkii::fullScalePeakVolts*gaussian(rng);
        if(noiseMask&Excess){
            const double powerUV=std::max(0.,1.82355e-6+3.17908e-4*g+3.02882e-3*g*g);
            out+=pink.next([&]{return gaussian(rng);})*std::sqrt(powerUV*(1+input*input)/6.907755278982137)*1e-6/mkii::fullScalePeakVolts;
        }
        if(noiseMask&Supply){
            phase+=120./(fs/8.);if(phase>=1)phase-=1.;
            const double pos=phase*ripple.size();const unsigned i=unsigned(pos);const double f=pos-i;
            out+=ripple[i]+f*(ripple[(i+1)&(ripple.size()-1)]-ripple[i]);
        }
        return out;
    }
    RationalBank<std::size(reduced::audio_pre)> pre;
    RationalBank<std::size(reduced::detector_pre)> detect;
    RationalBank<std::size(reduced::audio_post)> post;
    double fs=352800,ap=0,power=0,gr=0,lastGain=1,thresholdLevel=0,ratioSlope=0,makeupGain=1,priorX=0;
    double lastThreshold=-1,lastRatio=-1,lastMakeup=999,phase=0;
    double fastA=0,fastB=0,offA=0,offShelf=0,shelf1=0,shelf2=0,qPrev=0,cPrev=0,qDerLP=0,cDerLP=0,derAlpha=0,k2=0,dK2=0,k3=0,dK3=0;
    unsigned coeffClock=0;bool initialized=false;
    bool above=false;unsigned failure=0,noiseMask=0;
    std::array<double,1024> ripple{};ReducedPink pink;
    std::mt19937 rng{160208};std::normal_distribution<double> gaussian;
};
}
