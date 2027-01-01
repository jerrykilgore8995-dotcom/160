#pragma once

#include "Sparse_pass3.hpp"
#include "../../Wire.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cmath>
#include <vector>
#include <random>

namespace mkii::native {

constexpr double thermal = 1.380649e-23 * 300.15 / 1.602176634e-19;
constexpr double gmin = 1e-12;

// Signed terminal voltage and its two partial derivatives.
struct Jet {
    double value, p = 0.0, q = 0.0;
};
inline Jet operator+(Jet a, Jet b) { return {a.value+b.value,a.p+b.p,a.q+b.q}; }
inline Jet operator-(Jet a, Jet b) { return {a.value-b.value,a.p-b.p,a.q-b.q}; }
inline Jet operator*(Jet a, double b) { return {a.value*b,a.p*b,a.q*b}; }
inline Jet operator*(Jet a, Jet b) {
    return {a.value*b.value,a.p*b.value+a.value*b.p,a.q*b.value+a.value*b.q};
}
inline Jet operator/(Jet a, Jet b) {
    const double inv = 1.0/b.value, y = a.value*inv;
    return {y,(a.p-y*b.p)*inv,(a.q-y*b.q)*inv};
}
inline Jet squareRoot(Jet x) {
    const double value = std::sqrt(x.value), slope = 0.5/value;
    return {value,x.p*slope,x.q*slope};
}

inline double junctionExp(double x) {
    // The forward-junction load bounds x to [-3, 70]. Range reduction
    // keeps r within half a log(2), where this degree-eight series is
    // accurate to better than one part in a billion.
    const int exponent=static_cast<int>(x*1.4426950408889634+4.5)-4;
    const double r=x-exponent*0.6931471805599453;
    const double square=r*r, fourth=square*square;
    const double low=1+r+square*(0.5+r/6);
    const double high=(1.0/24+r/120)+square*(1.0/720+r/5040);
    const auto power=std::bit_cast<double>(static_cast<std::uint64_t>(exponent+1023)<<52);
    return (low+fourth*(high+fourth/40320))*power;
}

inline Jet junction(Jet volts, double emissionVoltage, double saturation) {
    if (saturation == 0) return {0};
    const double x = volts.value/emissionVoltage;
    if (x < -3) {
        const double a = 3.0/(2.718281828459045*x);
        const double cube = a*a*a, slope = saturation*3*cube/volts.value;
        return {-saturation*(1 + cube), slope*volts.p, slope*volts.q};
    }
    // The linear continuation above 1.8 V keeps a rejected Newton
    // iterate finite. It is outside the normal operating region.
    const double limited = std::min(x, 70.0);
    const double exp = junctionExp(limited), slope = saturation*exp/emissionVoltage;
    return {saturation*(exp*(1 + x-limited)-1), slope*volts.p, slope*volts.q};
}

inline Jet capacitance(Jet volts, double zero, double potential, double exponent, double fc) {
    if (zero == 0) return {0};
    const double knee = potential*fc;
    double value, slope;
    if (volts.value < knee) {
        const double x = 1-volts.value/potential;
        const double m = std::pow(x,-exponent);
        value = potential*zero*(1-x*m)/(1-exponent);
        slope = zero*m;
    } else {
        const double f = std::pow(1-fc,-exponent);
        const double offset = volts.value-knee;
        const double curvature = f*exponent/(potential*(1-fc));
        value = potential*zero*(1-(1-fc)*f)/(1-exponent)
                + zero*offset*(f+0.5*offset*curvature);
        slope = zero*(f+offset*curvature);
    }
    return {value,slope*volts.p,slope*volts.q};
}

struct Dual {
    double value, deriv=0;
    Dual(double v=0,double d=0):value(v),deriv(d){}
};
inline Dual operator+(Dual a,Dual b){return {a.value+b.value,a.deriv+b.deriv};}
inline Dual operator-(Dual a,Dual b){return {a.value-b.value,a.deriv-b.deriv};}
inline Dual operator-(Dual a){return {-a.value,-a.deriv};}
inline Dual operator*(Dual a,Dual b){return {a.value*b.value,a.deriv*b.value+a.value*b.deriv};}
inline Dual operator/(Dual a,Dual b){return {a.value/b.value,(a.deriv-a.value/b.value*b.deriv)/b.value};}
inline Dual dmin(Dual a,Dual b){return a.value<=b.value?a:b;}
inline Dual dmax(Dual a,Dual b){return a.value>=b.value?a:b;}
struct Behavior {int a,b,id; std::vector<int> deps;};
struct Constant { int kind; double value; };
struct R { int a,b; double conductance; int control; double excess=0; bool thermal=true; };
// Parallel OU relaxation processes approximate a one-sided 1/f PSD. Each
// has stationary variance d(log f); a multirate exact AR transition retains
// the very long time constants without an expensive update every substep.
struct PinkNoise {
    static constexpr int bands=14;
    struct Band { double state=0,a=0,sigma=0; unsigned stride=1, left=1; };
    std::array<Band,bands> bs{};
    double sum=0;
    template<class G> void prepare(double fs,G&& normal) {
        sum=0;
        constexpr double spacing=1.151292546497023; // half decade
        for(int i=0;i<bands;++i) {
            const double fc=.03162277660168379*std::exp(spacing*i);
            auto& b=bs[i];
            b.stride=std::max(1u,unsigned(fs/(32*fc)));
            b.left=b.stride;
            b.a=std::exp(-6.283185307179586*fc*b.stride/fs);
            // Finite-rate correction for the upper two relaxation bands:
            // fit the *source PSD* (not hardware output) to 1/f over
            // 20Hz–20kHz at the supported 44.1kHz/8x integration rate.
            const double variance=i==12?1.184:(i==13?1.42:spacing);
            b.sigma=std::sqrt(-std::expm1(-12.566370614359172*fc*b.stride/fs)*variance);
            b.state=std::sqrt(variance)*normal();sum+=b.state;
        }
    }
    template<class G> double next(G&& normal) {
        for(auto& b:bs) if(--b.left==0) {
            const double v=b.a*b.state+b.sigma*normal();
            sum+=v-b.state;b.state=v;b.left=b.stride;
        }
        return sum;
    }
};
struct C { int a,b; double value, alpha=0, beta=0, vb2=0, q1=0, q2=0, q=0;
    double charge(double u) const {
        if(vb2>0){const double x=u*u;return value*(u+x*(alpha+beta*u)/(1+x/vb2));}
        return value*u*(1+u*(alpha+beta*u));
    }
    double derivative(double u) const {
        if(vb2>0){const double x=u*u,d=1+x/vb2;return value*(1+(2*alpha*u+3*beta*x+beta*x*x/vb2)/(d*d));}
        return value*(1+u*(2*alpha+3*beta*u));
    } };
struct I { int a,b; double value; };
struct V { int a,b,k; double value; int rail=0; };
struct Control { int a,b,p,m; double gain; };
struct DModel { double is,n,cjo,vj,m,tt,fc,bv,ibv; };
struct QModel {
    double is,bf,nf,vaf,ikf,ise,ne,br,nr,var,ikr,isc,nc,cje,vje,mje,cjc,vjc,mjc,tf,tr,fc;
};
struct JModel { double vto,beta,is,lambda; };
struct D { int a,b; double q1=0,q2=0,q=0,slope=0,shot=0; std::array<int,4> slots{}; };
struct Q { int c,b,e; double f1=0,f2=0,f=0,r1=0,r2=0,r=0; Jet fq{},rq{}; double shotCE=0,shotBE=0,shotBC=0; int sign=1; std::array<int,9> slots{}; };
struct J { int d,g,s; double shotGS=0,shotGD=0,channelG=0; std::array<int,9> slots{}; };

struct Circuit {
    int size=0,nodes=0,out=0,control=0,level=0,outMinus=0,drive=0,rectout=0;
    std::vector<Constant> constants;
    std::vector<R> resistors;
    std::vector<C> capacitors;
    std::vector<I> currents;
    std::vector<V> sources;
    std::vector<Control> controlled;
    std::vector<Behavior> behaviors;
    std::vector<D> diodes;
    std::vector<Q> bjts;
    std::vector<J> jfets;
    std::vector<double> bias;
};
#include "Deck.hpp"

class Solver {
public:
    Solver() { loadDeck(deck); }
    bool prepare(double rate) {
        x = deck.bias;
        previous = x;
        fixed.resize(deck.constants.size());
        lastThreshold=lastRatio=lastMakeup=-1e99;
        supply(0,1.228,1,0);
        setPot(1,.999); setPot(3,.001); setPot(5,.5);
        lastThreshold=lastRatio=lastMakeup=-1e99;
        matrix.resize(deck.size);
        // Include the transient structure in the symbolic factorization.
        // The actual initial solve below uses zero integration conductance.
        hostRate=rate;
        inverse = 1.5*rate;
        history1 = -2.0*rate;
        history2 = 0.5*rate;
        diodeStorage.clear();
        bjtStorage.clear();
        stampLinear();
        stampNonlinear<true>();
        if (!matrix.prepare()) return false;
        cacheNonlinearSlots();
        prepareLinear();
#if __has_include("GeneratedSolve.hpp")
        generatedResidual=findGeneratedResidual(rate);
#endif
        accept(true);
        inverse = 1.5*rate;
        history1 = -2.0*rate;
        history2 = 0.5*rate;
        noiseRhs.assign(deck.size,0);
        savedNodes.resize(deck.size);
        savedHistory.resize(deck.capacitors.size()+deck.diodes.size()+2*deck.bjts.size());
        misses = 0;
        subdivisions=0;
        lastInput=0;
        return true;
    }

    double step(double input, double threshold, double ratio, double makeup) {
        supply(input,threshold,ratio,makeup);
        prepareNoise();
        prepareHistory();
        std::copy(previous.begin(),previous.end(),x.begin());
        if (newton(40,0.16) || continueSource(input,threshold,ratio,makeup)) {
            accept(false);
            lastInput=input;
        } else if (retry(input,threshold,ratio,makeup)) {
            lastInput=input;
            ++subdivisions;
        } else {
            std::copy(previous.begin(),previous.end(),x.begin());
            if(noiseMask&Junction)stampNonlinear<false>(); // restore device noise operating point
            ++misses;
        }
        return (x[deck.out]-x[deck.outMinus])/fullScalePeakVolts;
    }

    // Legacy call retained for existing diagnostics; production enables all
    // physical sources explicitly. Noise groups can be isolated on the bench.
    enum Noise : unsigned { Johnson=1, Excess=2, Junction=4, Supply=8, All=15 };
    void enableResistorNoise(unsigned seed) { enableCircuitNoise(seed,Johnson); }
    void enableCircuitNoise(unsigned seed,unsigned mask=All) {
        noiseMask=mask;resistorNoise=mask!=0;rng.seed(seed);gaussian.reset();
        pink.clear();pink.resize(deck.resistors.size());
        auto n=[&]{return gaussian(rng);};
        if(mask&Excess)for(size_t i=0;i<pink.size();++i)
            if(deck.resistors[i].excess>0)pink[i].prepare(hostRate,n);
        railPhase=0; rawRail={24.,24.}; railAverage={24.,24.};
    }
    double controlVolts() const { return x[deck.control]; }
    double levelVolts() const { return x[deck.level]; }
    double gainReductionDb() const { return std::max(0.0,-x[deck.drive]*.5/.002981); }
    bool aboveThreshold() const { return x[deck.rectout]<-.001; }
    int operations() const { return matrix.operationCount(); }
    void emitSolver(std::ostream& code,std::string_view name) const {
        matrix.emit(code,name);
        code<<"inline void rhs_"<<name<<"(double* __restrict y,const double* __restrict v) {\n";
        for (const auto& row : linearRows) {
            code<<"    double r"<<row.row<<"=y["<<row.row<<"];\n";
            for (int j=row.begin;j<row.end;++j)
                code<<"    r"<<row.row<<"+="<<std::hexfloat<<terms[j].g<<std::defaultfloat
                    <<"*v["<<terms[j].column<<"];\n";
            code<<"    y["<<row.row<<"]=r"<<row.row<<";\n";
        }
        code<<"}\n";
    }
    unsigned failures() const { return misses; }
    unsigned fallbackCount() const {return pivotFallbacks;}
    unsigned refinedSamples() const { return subdivisions; }
    double rawOutput() const { return x[deck.out]-x[deck.outMinus]; }
#ifdef MKII_REFERENCE_EXPORT
    double diagnosticNode(int index) const { return x.at(index); }
    // Destructive offline diagnostic. Extract two raw, uneliminated MNA
    // Jacobians at the settled operating point, with integration disabled
    // or a unit-scaled charge derivative. It is not used by the runtime.
    void exportContinuousLinearization(std::ostream& out,double makeup=0.) {
        const auto write=[&](const auto& v){out.write(reinterpret_cast<const char*>(&v),sizeof(v));};
        const auto vec=[&](const std::vector<double>& v){
            out.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(double));
        };
        const auto stamp=[&](double input,double scale){
            inverse=scale;history1=history2=0;
            supply(input,.2,1,makeup);
            matrix.resize(deck.size);diodeStorage.clear();bjtStorage.clear();
            stampLinear();stampNonlinear<true>();
        };
        write(deck.size);write(deck.out);write(deck.outMinus);
        const double fullScale=fullScalePeakVolts, scale=1e6,eps=1e-4;
        write(fullScale);write(scale);write(eps);
        for(double a:{0.,scale}){
            stamp(0,a);vec(matrix.rawDense());
            stamp(eps,a);auto hi=matrix.rhs;
            stamp(-eps,a);for(int i=0;i<deck.size;++i)hi[i]=(hi[i]-matrix.rhs[i])/(2*eps);
            vec(hi);
        }
    }
    void exportNoiseSources(std::ostream& out) const {
        auto source=[&](int group,int a,int b,double white,double pinkPSD){
            if(white>0 || pinkPSD>0)out<<group<<","<<a<<","<<b<<","<<white<<","<<pinkPSD<<"\n";
        };
        for(const auto& d:deck.resistors) {
            const double g=d.control?controlG[d.control]:d.conductance;
            if(d.thermal)source(1,d.a,d.b,4*kT*g,0);
            const double i=g*(noiseVoltage(d.a)-noiseVoltage(d.b))*d.excess;
            source(2,d.a,d.b,0,i*i/std::log(10.));
        }
        for(const auto& d:deck.diodes)source(4,d.a,d.b,2*electron*d.shot,0);
        for(const auto& d:deck.bjts) {
            source(4,d.c,d.e,2*electron*d.shotCE,0);
            source(4,d.b,d.e,2*electron*d.shotBE,0);
            source(4,d.b,d.c,2*electron*d.shotBC,0);
        }
        for(const auto& d:deck.jfets) {
            source(4,d.g,d.s,2*electron*d.shotGS,0);
            source(4,d.g,d.d,2*electron*d.shotGD,0);
            source(4,d.d,d.s,4*kT*d.channelG,0);
        }
        int pos=-1,neg=-1;
        for(const auto& d:deck.sources) {
            if(d.rail==1)pos=d.k;
            if(d.rail==2)neg=d.k;
        }
        source(8,pos,neg,7.5e-6*7.5e-6/9900.,0);
        source(8,neg,-1,20e-9*20e-9,0);
    }
#endif

private:
    struct History { double previous, older; };

    template<class Operation>
    void visitHistory(Operation operation) {
        std::size_t at=0;
        for (auto& d : deck.capacitors) operation(savedHistory[at++],d.q1,d.q2);
        for (auto& d : deck.diodes) operation(savedHistory[at++],d.q1,d.q2);
        for (auto& d : deck.bjts) {
            operation(savedHistory[at++],d.f1,d.f2);
            operation(savedHistory[at++],d.r1,d.r2);
        }
    }

    // Independent physical stochastic sources with one-sided density convention.
    // Held over Newton/continuation/substeps; numerical iteration never redraws.
    void addNoise(int a,int b,double i) {
        if(a>=0)noiseRhs[a]-=i;
        if(b>=0)noiseRhs[b]+=i;
    }
    static constexpr double kT=1.380649e-23*300.15, electron=1.602176634e-19;
    double noiseVoltage(int node) const {return node>=0?previous[node]:fixed[-node-1];}
    void prepareNoise() {
        if(!resistorNoise)return;
        std::fill(noiseRhs.begin(),noiseRhs.end(),0.);
        auto n=[&]{return gaussian(rng);};
        for(size_t index=0;index<deck.resistors.size();++index) {
            const auto& d=deck.resistors[index];
            const double g=d.control?controlG[d.control]:d.conductance;
            double i=0;
            if((noiseMask&Johnson)&&d.thermal)i=std::sqrt(2*kT*g*hostRate)*n();
            if((noiseMask&Excess)&&d.excess>0) {
                const double bias=noiseVoltage(d.a)-noiseVoltage(d.b);
                i+=g*bias*d.excess/std::sqrt(std::log(10.))*pink[index].next(n);
            }
            addNoise(d.a,d.b,i);
        }
        if(noiseMask&Junction) {
            auto shot=[&](int a,int b,double flow){if(flow>0)addNoise(a,b,std::sqrt(electron*flow*hostRate)*n());};
            for(const auto& d:deck.diodes)shot(d.a,d.b,d.shot);
            for(const auto& d:deck.bjts){shot(d.c,d.e,d.shotCE);shot(d.b,d.e,d.shotBE);shot(d.b,d.c,d.shotBC);}
            for(const auto& d:deck.jfets) {
                shot(d.g,d.s,d.shotGS);shot(d.g,d.d,d.shotGD);
                if(d.channelG>0)addNoise(d.d,d.s,std::sqrt(2*kT*d.channelG*hostRate)*n());
            }
        }
        if(noiseMask&Supply) {
            // Reduced secondary/bridge/reservoir solution at the actual
            // internal sample rate. Original C2/C3=470uF, full-wave 60Hz.
            // T1 secondary RMS and winding resistance are estimates pending
            // winding data; no output hiss or arbitrary hum injection.
            railPhase+=6.283185307179586*60/hostRate;
            if(railPhase>=6.283185307179586)railPhase-=6.283185307179586;
            constexpr double cap=470e-6, winding=2., vf=.7;
            const double crest=18.*std::sqrt(2.)*std::abs(std::cos(railPhase))-vf;
            std::array<double,2> load{.002,.002}; // 723/negative regulator own bias allowance
            for(const auto& d:deck.sources)if(d.rail) {
                const int side=(d.rail==2||d.rail==4)?1:0;
                const double current=previous[d.k]*(side?1.:-1.);
                load[side]+=std::max(0.,current);
            }
            for(int side=0;side<2;++side) {
                const double free=rawRail[side]-load[side]/(cap*hostRate);
                if(crest>free) {
                    const double equilibrium=crest-winding*load[side];
                    rawRail[side]=equilibrium+(rawRail[side]-equilibrium)*std::exp(-1/(hostRate*winding*cap));
                } else rawRail[side]=free;
                railAverage[side]+=(rawRail[side]-railAverage[side])*(-std::expm1(-1/(hostRate*.2)));
            }
            // Datasheet's 86 dB ripple rejection with reference bypass.
            // The original's C5 is 22uF, so this is a conservative equivalent
            // rather than a claim of an extracted regulator noise spectrum.
            constexpr double rejection=5.011872336272725e-5;
            constexpr double en=7.5e-6/std::sqrt(9900.);
            const double referenceNoise=en*std::sqrt(hostRate/2)*n();
            // Separate negative tracker amplifier noise. The shared 723
            // reference is correlated with opposite polarity at +/-15V.
            constexpr double tracker=20e-9;
            const double positive=rejection*(rawRail[0]-railAverage[0])+referenceNoise;
            const double negative=-(referenceNoise+rejection*(rawRail[1]-railAverage[1]))+tracker*std::sqrt(hostRate/2)*n();
            for(const auto& d:deck.sources) {
                if(d.rail==1)noiseRhs[d.k]+=positive;
                if(d.rail==2)noiseRhs[d.k]+=negative;
                if(d.rail==3)noiseRhs[d.k]+=rawRail[0]-24.;
                if(d.rail==4)noiseRhs[d.k]+=24.-rawRail[1];
            }
        }
    }

    void prepareHistory() {
        std::copy(constantRhs.begin(),constantRhs.end(),sampleRhs.begin());
        if(resistorNoise)for(size_t i=0;i<sampleRhs.size();++i)sampleRhs[i]+=noiseRhs[i];
        for (const auto& term : knownTerms)
            sampleRhs[term.row]+=term.g*fixed[term.column];
        for (const auto& d : deck.capacitors) {
            const double charge=history1*d.q1+history2*d.q2;
            if (d.a>=0) sampleRhs[d.a]-=charge;
            if (d.b>=0) sampleRhs[d.b]+=charge;
        }
    }

    bool continueSource(double input,double threshold,double ratio,double makeup) {
        // Try a numerical continuation before changing the time integration.
        for (int count : {2,4,8}) {
            std::copy(previous.begin(),previous.end(),x.begin());
            int i=1;
            for (;i<=count;++i) {
                supply(std::lerp(lastInput,input,static_cast<double>(i)/count),threshold,ratio,makeup);
                prepareHistory(); if (!newton(40,0.16)) break;
            }
            if (i>count) return true;
        }
        return false;
    }

    bool retry(double input,double threshold,double ratio,double makeup) {
        std::copy(previous.begin(),previous.end(),savedNodes.begin());
        visitHistory([](History& save,double& q1,double& q2){save={q1,q2};});
        const auto restore=[&] {
            std::copy(savedNodes.begin(),savedNodes.end(),previous.begin());
            std::copy(savedNodes.begin(),savedNodes.end(),x.begin());
            visitHistory([](const History& save,double& q1,double& q2){q1=save.previous;q2=save.older;});
        };
        bool solved=false;
        // Advance physical time with backward Euler on the shorter steps.
        // The next host sample resumes BDF2 with history on the host grid.
        for (int count : {2,4,8,16,32,64}) {
            restore();
            inverse=count*hostRate;
            history1=-inverse;
            history2=0;
            solved=true;
            for (int i=1;i<=count;++i) {
                supply(std::lerp(lastInput,input,static_cast<double>(i)/count),threshold,ratio,makeup);
                prepareHistory();
                if (!newton(40,0.16)) {solved=false;break;}
                accept(false);
            }
            if (solved) break;
        }
        if (solved) visitHistory([](const History& save,double&,double& q2){q2=save.previous;});
        else restore();
        inverse=1.5*hostRate;
        history1=-2.0*hostRate;
        history2=0.5*hostRate;
        return solved;
    }

    double v(int k) const { return k<0 ? fixed[-k-1] : x[k]; }
    void current(int a,int b,double i) {
        // The linear system solves for the negative residual.
        if (a>=0) matrix.rhs[a]-=i;
        if (b>=0) matrix.rhs[b]+=i;
    }
    void derivatives(int a,int b,int p,int n,double g) {
        matrix.add(a,p,g);
        matrix.add(a,n,-g);
        matrix.add(b,p,-g);
        matrix.add(b,n,g);
    }
    void conduct(int a,int b,double g) {
        current(a,b,(v(a)-v(b))*g);
        derivatives(a,b,a,b,g);
    }
    template<bool sizing>
    void terminal(int node,int c,int b,int e,int sign,Jet j,const int* slots) {
        if (node>=0) matrix.rhs[node]-=sign*j.value;
        if constexpr (sizing) {
            matrix.add(node,c,-j.q);
            matrix.add(node,b,j.p+j.q);
            matrix.add(node,e,-j.p);
        } else {
            matrix.addSlot(slots[0],-j.q);
            matrix.addSlot(slots[1],j.p+j.q);
            matrix.addSlot(slots[2],-j.p);
        }
    }

    void cacheNonlinearSlots() {
        const auto assign=[&](auto& slots,const auto& nodes) {
            int at=0;
            for (int row : nodes) for (int col : nodes) slots[at++]=matrix.slot(row,col);
        };
        for (auto& d : deck.diodes) assign(d.slots,std::array{d.a,d.b});
        for (auto& d : deck.bjts) assign(d.slots,std::array{d.c,d.b,d.e});
        for (auto& d : deck.jfets) assign(d.slots,std::array{d.d,d.g,d.s});
    }

    // The controls change actual potentiometer segments, never detector timing.
    void setPot(int first,double p) {
        p=std::clamp(p,.00005,.99995);
        const bool reversed=first==5;
        controlG[first]=1.0/std::max(1.0,20000*(reversed?p:1-p));
        controlG[first+1]=1.0/std::max(1.0,20000*(reversed?1-p:p));
    }
    void supply(double input,double threshold,double ratio,double makeup) {
        const double vin=input*.5*fullScalePeakVolts;
        if (threshold!=lastThreshold) {
            lastThreshold=threshold;
            const double level=-.011-.006*20*std::log10(std::max(1e-6,threshold)/1.228);
            const double target=523000*(15./909000-level/5490);
            double lo=0,hi=1;
            for(int i=0;i<32;++i) {
                double p=(lo+hi)*.5;
                double w=15*(2*p-1)/(1+20000*p*(1-p)/523000);
                if(w<target)lo=p;else hi=p;
            }
            setPot(1,(lo+hi)*.5);
        }
        if (ratio!=lastRatio) {
            lastRatio=ratio;
            // Calibrated panel ratio denotes the measured input/output slope.
            // The R69/R71/R72 loading, actual 200 control sensitivity and
            // selected R30/R48 divider give a 0.99170650 full-wiper control
            // fraction. Invert the actual trimmed pot network for each mark.
            constexpr double fullWiperSlope=0.9917065005287282;
            double target=std::clamp((1-1/std::max(1.,ratio))/fullWiperSlope,0.,1.);
            double lo=0,hi=1;
            for(int i=0;i<32;++i) {
                double p=(lo+hi)*.5;
                double a=1/(1/std::max(1.,20000*(1-p))+1./7500+1./(2400+9042.563455578838));
                double b=std::max(1.,20000*p);
                if(b/(a+b)<target)lo=p;else hi=p;
            }
            setPot(3,(lo+hi)*.5);
        }
        if(makeup!=lastMakeup) {
            lastMakeup=makeup;
            // VCA control polarity is negative for attenuation, positive for gain.
            // 200||200 ohms and 24.9k sum resistor determine gain-pot sensitivity.
            const double target=makeup*.002981;
            double lo=0,hi=1;
            for(int i=0;i<32;++i) {
                const double p=(lo+hi)*.5;
                const double cv=30*(p-.5)*100/(24900+100+20000*p*(1-p));
                if(cv<target)lo=p;else hi=p;
            }
            setPot(5,(lo+hi)*.5);
        }
        for (std::size_t i=0;i<deck.constants.size();++i) {
            const auto& c=deck.constants[i];
            fixed[i]=c.kind==1?vin:(c.kind==2?-vin:c.value);
        }
    }

    void stampLinear() {
        for (const auto& d : deck.resistors) conduct(d.a,d.b,d.control ? controlG[d.control] : d.conductance);
        for (auto& d : deck.capacitors) {
            d.q=d.charge(v(d.a)-v(d.b));
            current(d.a,d.b,inverse*d.q+history1*d.q1+history2*d.q2);
            derivatives(d.a,d.b,d.a,d.b,inverse*d.derivative(v(d.a)-v(d.b)));
        }
        for (const auto& d : deck.currents) current(d.a,d.b,d.value);
        for (const auto& d : deck.sources) {
            current(d.a,d.b,x[d.k]);
            derivatives(d.a,d.b,d.k,-1,1);
            current(d.k,-1,v(d.a)-v(d.b)-d.value);
            derivatives(d.k,-1,d.a,d.b,1);
        }
        for (const auto& d : deck.controlled) {
            current(d.a,d.b,(v(d.p)-v(d.m))*d.gain);
            derivatives(d.a,d.b,d.p,d.m,d.gain);
        }
    }

    void prepareLinear() {
        const int n = deck.size;
        const int columns = n+static_cast<int>(fixed.size());
        std::vector<double> dense(n*columns,0.0);
        constantRhs.assign(n,0);
        sampleRhs.resize(n);
        ratioResistors.clear();
        terms.clear();
        knownTerms.clear();
        linearRows.clear();
        matrix.clear();
        const auto bind = [&](int row,int col,double g) {
            if (row<0) return;
            if (col>=0) matrix.add(row,col,g);
            else if (deck.constants[-col-1].kind == 0) {
                constantRhs[row] -= g*fixed[-col-1];
                return;
            }
            dense[row*columns+(col<0?n-col-1:col)] -= g;
        };
        const auto branch = [&](int a,int b,int p,int m,double g) {
            bind(a,p,g); bind(a,m,-g); bind(b,p,-g); bind(b,m,g);
        };
        const auto dc = [&](int a,int b,double i) {
            if (a>=0) constantRhs[a]-=i;
            if (b>=0) constantRhs[b]+=i;
        };
        for (const auto& d : deck.resistors) {
            if (d.control) ratioResistors.push_back(d);
            else branch(d.a,d.b,d.a,d.b,d.conductance);
        }
        for (const auto& d : deck.capacitors) branch(d.a,d.b,d.a,d.b,inverse*d.value);
        for (const auto& d : deck.currents) dc(d.a,d.b,d.value);
        for (const auto& d : deck.sources) {
            branch(d.a,d.b,d.k,-1,1);
            branch(d.k,-1,d.a,d.b,1);
            dc(d.k,-1,-d.value);
        }
        for (const auto& d : deck.controlled) branch(d.a,d.b,d.p,d.m,d.gain);
        std::vector<int> mutableSlots;
        for (const auto& d : deck.diodes) mutableSlots.insert(mutableSlots.end(),d.slots.begin(),d.slots.end());
        for (const auto& d : deck.bjts) mutableSlots.insert(mutableSlots.end(),d.slots.begin(),d.slots.end());
        for (const auto& d : deck.jfets) mutableSlots.insert(mutableSlots.end(),d.slots.begin(),d.slots.end());
        for (const auto& d:deck.behaviors) for(int n:d.deps) {
            mutableSlots.push_back(matrix.slot(d.a,n));mutableSlots.push_back(matrix.slot(d.b,n));
        }
        const auto capacitanceOrRatio=[&](int a,int b) {
            for (int r : {a,b}) for (int c : {a,b}) mutableSlots.push_back(matrix.slot(r,c));
        };
        for (const auto& d : ratioResistors) capacitanceOrRatio(d.a,d.b);
        for (const auto& d : deck.capacitors) capacitanceOrRatio(d.a,d.b);
        matrix.cacheLinearPart(mutableSlots);
        for (int row=0;row<n;++row) {
            const auto begin=static_cast<int>(terms.size());
            for (int col=0;col<columns;++col) {
                const double g=dense[row*columns+col];
                if (g!=0) {
                    if (col<n) terms.push_back({col,g});
                    else knownTerms.push_back({row,col-n,g});
                }
            }
            const auto end=static_cast<int>(terms.size());
            if (begin!=end) linearRows.push_back({row,begin,end});
        }
    }

    void stampStep() {
        matrix.startIteration(sampleRhs);
#if __has_include("GeneratedSolve.hpp")
        if (generatedResidual) generatedResidual(matrix.rhs.data(),x.data());
        else
#endif
        for (const auto& row : linearRows) {
            double sum=matrix.rhs[row.row];
            for (int j=row.begin;j<row.end;++j)
                sum+=terms[j].g*x[terms[j].column];
            matrix.rhs[row.row]=sum;
        }
        const double delta=inverse-1.5*hostRate;
        if (delta!=0)
            for (const auto& d : deck.capacitors) conduct(d.a,d.b,delta*d.value);
        for(const auto& d:deck.capacitors) if(d.alpha!=0 || d.beta!=0) {
            const double u=v(d.a)-v(d.b);
            current(d.a,d.b,inverse*(d.charge(u)-d.value*u));
            derivatives(d.a,d.b,d.a,d.b,inverse*(d.derivative(u)-d.value));
        }
        for (const auto& d : ratioResistors) conduct(d.a,d.b,controlG[d.control]);
        stampNonlinear<false>();
    }

    template<bool sizing>
    void stampNonlinear() {
        for(const auto& d:deck.behaviors) {
            auto run=[&](int seed){return evaluate_behavior(d.id,[&](int j){return Dual(v(d.deps[j]), j==seed?1.:0.);});};
            current(d.a,d.b,run(-1).value);
            for(int j=0;j<(int)d.deps.size();++j){double g=run(j).deriv;matrix.add(d.a,d.deps[j],g);matrix.add(d.b,d.deps[j],-g);}
        }
        stamp_diodes([&]<DModel m>(int begin,int count) {
        for (int at=begin;at<begin+count;++at) {
            auto& d=deck.diodes[at];
            const Jet voltage{v(d.a)-v(d.b),1,0};
            Jet i=junction(voltage,m.n*thermal,m.is);
            const double diffusionShot=std::max(0.,i.value+m.is)+m.is;
            double avalancheShot=0;
            if constexpr (m.bv>0) {
                // Reverse exponential avalanche. BV/IBV specified at the measured knee.
                const double z=(-voltage.value-m.bv)/(m.n*thermal);
                if(z>-25) {
                    const double cap=std::min(z,60.0), ex=std::exp(cap);
                    avalancheShot=m.ibv*ex*(1+z-cap);
                    i.value -= avalancheShot;
                    i.p += m.ibv*ex/(m.n*thermal);
                }
            }
            d.shot=diffusionShot+avalancheShot;
            double j=i.value+voltage.value*gmin;
            double g=i.p+gmin;
            if constexpr (m.cjo!=0 || m.tt!=0) {
                if constexpr (sizing) diodeStorage.push_back(at);
                const Jet q=capacitance(voltage,m.cjo,m.vj,m.m,m.fc)+i*m.tt;
                d.q=q.value;
                d.slope=q.p;
                j+=inverse*d.q+history1*d.q1+history2*d.q2;
                g+=inverse*q.p;
            }
            current(d.a,d.b,j);
            if constexpr (sizing) derivatives(d.a,d.b,d.a,d.b,g);
            else {
                matrix.addSlot(d.slots[0],g);
                matrix.addSlot(d.slots[1],-g);
                matrix.addSlot(d.slots[2],-g);
                matrix.addSlot(d.slots[3],g);
            }
        }
        });
        stamp_bjts([&]<QModel m,int sign>(int begin,int count) {
        for (int at=begin;at<begin+count;++at) {
            auto& d=deck.bjts[at];
            const Jet be{sign*(v(d.b)-v(d.e)),1,0},bc{sign*(v(d.b)-v(d.c)),0,1};
            const Jet f=junction(be,m.nf*thermal,m.is),r=junction(bc,m.nr*thermal,m.is);
            const Jet inf=be*(m.var ? 1.0/m.var : 0.0)+bc*(m.vaf ? 1.0/m.vaf : 0.0);
            Jet baseCharge=Jet{1}-inf;
            if (m.ikf || m.ikr) {
                const Jet knee=Jet{1}+(f*(m.ikf ? 1.0/m.ikf : 0.0)+r*(m.ikr ? 1.0/m.ikr : 0.0))*4;
                baseCharge=baseCharge/(Jet{0.5}+squareRoot(knee)*0.5);
            }
            const Jet transport=(f-r)*baseCharge;
            Jet ibf=f*(1/m.bf)+junction(be,m.ne*thermal,m.ise)+be*gmin;
            Jet ibr=r*(1/m.br)+junction(bc,m.nc*thermal,m.isc)+bc*gmin;
            d.shotCE=(std::max(f.value+m.is,0.)+std::max(r.value+m.is,0.))*std::abs(baseCharge.value);
            d.shotBE=std::max(0.,ibf.value-be.value*gmin+m.is/m.bf+m.ise)+m.is/m.bf+m.ise;
            d.shotBC=std::max(0.,ibr.value-bc.value*gmin+m.is/m.br+m.isc)+m.is/m.br+m.isc;
            if constexpr (m.cje!=0 || m.tf!=0 || m.cjc!=0 || m.tr!=0) {
                if constexpr (sizing) {
                    bjtStorage.push_back(at);
                    d.sign=sign;
                }
                if constexpr (m.cje!=0 || m.tf!=0) {
                    Jet qf=capacitance(be,m.cje,m.vje,m.mje,m.fc);
                    if (m.tf && be.value>0) qf=qf+f*baseCharge*m.tf;
                    d.f=qf.value;
                    d.fq=qf;
                    ibf=ibf+qf*inverse;
                    ibf.value+=history1*d.f1+history2*d.f2;
                }
                if constexpr (m.cjc!=0 || m.tr!=0) {
                    const Jet qr=capacitance(bc,m.cjc,m.vjc,m.mjc,m.fc)+r*m.tr;
                    d.r=qr.value;
                    d.rq=qr;
                    ibr=ibr+qr*inverse;
                    ibr.value+=history1*d.r1+history2*d.r2;
                }
            }
            terminal<sizing>(d.c,d.c,d.b,d.e,sign,transport-ibr,d.slots.data());
            terminal<sizing>(d.b,d.c,d.b,d.e,sign,ibf+ibr,d.slots.data()+3);
            terminal<sizing>(d.e,d.c,d.b,d.e,sign,(transport+ibf)*-1,d.slots.data()+6);
        }
        });
        stamp_jfets([&]<JModel m,int sign>(int begin,int count) {
        for (int at=begin;at<begin+count;++at) {
            auto& d=deck.jfets[at];
            const Jet gs{sign*(v(d.g)-v(d.s)),1,0},gd{sign*(v(d.g)-v(d.d)),0,1};
            const Jet ds=gs-gd;
            const bool reverse=ds.value<0;
            const Jet u=(reverse ? gd : gs)-Jet{m.vto};
            const Jet vd=ds*(reverse ? -1 : 1);
            const Jet beta=Jet{m.beta}+vd*(m.beta*m.lambda);
            const Jet ids=u.value<=0 ? Jet{0} : beta*(vd.value>=u.value ? u*u : vd*(u*2-vd));
            const Jet id=ids*(reverse ? -1 : 1);
            const Jet igs=junction(gs,thermal,m.is)+gs*gmin;
            const Jet igd=junction(gd,thermal,m.is)+gd*gmin;
            d.shotGS=std::max(0.,igs.value-gs.value*gmin+m.is)+m.is;
            d.shotGD=std::max(0.,igd.value-gd.value*gmin+m.is)+m.is;
            d.channelG=(2./3)*std::abs(id.p+id.q);
            terminal<sizing>(d.d,d.d,d.g,d.s,sign,id-igd,d.slots.data());
            terminal<sizing>(d.g,d.d,d.g,d.s,sign,igs+igd,d.slots.data()+3);
            terminal<sizing>(d.s,d.d,d.g,d.s,sign,(id+igs)*-1,d.slots.data()+6);
        }
        });
    }

    bool newton(int iterations,double limit) {
        for (int iter=0;iter<iterations;++iter) {
            stampStep();
            if (!matrix.solve()) {
                // Fixed Markowitz pivots can vanish during device-region changes.
                // Rebuild the *uneliminated* physical Jacobian, not the cached LU.
                ++pivotFallbacks;
                std::swap(matrix,fallback);
                matrix.resize(deck.size);
                diodeStorage.clear();bjtStorage.clear();
                stampLinear();stampNonlinear<true>();
                if(resistorNoise)for(size_t i=0;i<matrix.rhs.size();++i)matrix.rhs[i]+=noiseRhs[i];
                const bool ok=matrix.solveRaw();
                auto delta=matrix.x;
                std::swap(matrix,fallback);
                if(!ok)return false;
                matrix.x=std::move(delta);
            }
            double maxNode=0, maxBranch=0;
            for (int i=0;i<deck.nodes;++i) maxNode=std::max(maxNode,std::abs(matrix.x[i]));
            for (int i=deck.nodes;i<deck.size;++i) maxBranch=std::max(maxBranch,std::abs(matrix.x[i]));
            if (maxNode<1e-5 && maxBranch<1e-8) {
                const auto delta=[&](int n){return n<0?0:matrix.x[n];};
                for (int i=0;i<deck.size;++i) x[i]+=matrix.x[i];
                for (const int at : diodeStorage) {
                    auto& d=deck.diodes[at];
                    d.q+=d.slope*(delta(d.a)-delta(d.b));
                }
                for (const int at : bjtStorage) {
                    auto& d=deck.bjts[at];
                    const double f=d.sign*(delta(d.b)-delta(d.e));
                    const double r=d.sign*(delta(d.b)-delta(d.c));
                    d.f+=d.fq.p*f+d.fq.q*r;
                    d.r+=d.rq.p*f+d.rq.q*r;
                }
                return true;
            }
            double scale=1;
            // Limit the step across junctions, not harmless movement of
            // high-gain op-amp internal nodes or ideal source currents.
            const auto delta=[&](int n){return n<0?0:matrix.x[n];};
            double junctionDelta=0;
            if (maxNode>0.5*limit) {
            for (const auto& d : deck.diodes)
                junctionDelta=std::max(junctionDelta,std::abs(delta(d.a)-delta(d.b)));
            for (const auto& d : deck.bjts)
                junctionDelta=std::max({junctionDelta,std::abs(delta(d.b)-delta(d.e)),
                                        std::abs(delta(d.b)-delta(d.c))});
            for (const auto& d : deck.jfets)
                junctionDelta=std::max(junctionDelta,std::abs(delta(d.g)-delta(d.s)));
            if (junctionDelta>limit) scale=limit/junctionDelta;
            }
            for (int i=0;i<deck.size;++i) x[i]+=scale*matrix.x[i];
        }
        return false;
    }

    void accept(bool dc) {
        for (auto& d : deck.capacitors) {
            d.q=d.charge(v(d.a)-v(d.b));
            d.q2=dc?d.q:d.q1;
            d.q1=d.q;
        }
        for (const int i : diodeStorage) {
            auto& d=deck.diodes[i];
            d.q2=dc?d.q:d.q1;
            d.q1=d.q;
        }
        for (const int i : bjtStorage) {
            auto& d=deck.bjts[i];
            d.f2=dc?d.f:d.f1;
            d.f1=d.f;
            d.r2=dc?d.r:d.r1;
            d.r1=d.r;
        }
        std::copy(x.begin(), x.end(), previous.begin());
    }

    struct Term { int column; double g; };
    Circuit deck;
    std::vector<R> ratioResistors;
    std::vector<Term> terms;
    struct KnownTerm {int row,column;double g;};
    struct LinearRow {int row,begin,end;};
    std::vector<KnownTerm> knownTerms;
    std::vector<LinearRow> linearRows;
#if __has_include("GeneratedSolve.hpp")
    GeneratedResidual generatedResidual=nullptr;
#endif
    std::vector<int> diodeStorage,bjtStorage;
    std::vector<double> constantRhs,sampleRhs;
    Sparse matrix,fallback; unsigned pivotFallbacks=0;
    std::vector<double> x,previous,fixed,savedNodes,noiseRhs;
    bool resistorNoise=false;
    unsigned noiseMask=0; double railPhase=0;
    std::array<double,2> rawRail{24.,24.},railAverage{24.,24.};
    std::vector<PinkNoise> pink;
    std::mt19937_64 rng;
    std::normal_distribution<double> gaussian;
    std::vector<History> savedHistory;
    double inverse=0,history1=0,history2=0;
    std::array<double,7> controlG{};
    double lastThreshold=0,lastRatio=0,lastMakeup=0,lastInput=0;
    double hostRate=0;
    unsigned misses=0,subdivisions=0;
};
}

