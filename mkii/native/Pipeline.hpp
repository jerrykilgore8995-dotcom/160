#pragma once

// This branch selects the original dbx 200/208 circuit by default.
#ifndef MKII_LEGACY_RUNTIME
#define MKII_VINTAGE 1
#endif

#ifdef MKII_VINTAGE
#include "vintage/RateBridge.hpp"
#else
#include "Circuit.hpp"
#endif
#include "Api.hpp"
#ifndef MKII_VINTAGE
#include "OutputResponse.hpp"
#endif

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>
#include <limits>
#include <cmath>
#include <numbers>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mkii::native {
#ifdef MKII_VINTAGE
// Native physical output response, with no legacy digital EQ correction.
struct OutputResponse { void prepare(double) {} double process(double v) {return v;} };
#endif

// Each channel owns its circuit state and a single-producer, single-consumer ring.
// The callback submits and reads samples without locking or waiting in live mode.
class Pipeline {
public:
    static constexpr int latency = 512;
    static constexpr std::uint64_t capacity = 16384;
    static_assert((capacity & (capacity-1))==0);

    ~Pipeline() {stop();}
    Pipeline()=default;
    Pipeline(const Pipeline&)=delete;
    Pipeline& operator=(const Pipeline&)=delete;

    bool prepare(double rate,int channels,int delaySamples=latency) {
        stop();
        if (channels<1 || channels>2 || delaySamples<128 || delaySamples>=static_cast<int>(capacity)-512)
            return false;
        #ifdef MKII_VINTAGE
        if(delaySamples<RateBridge::latency)return false;
#endif
        delay=static_cast<std::uint64_t>(delaySamples);
#ifdef MKII_VINTAGE
        // Independent hardware noise for separate instances/channels; the
        // explicit seed in the offline probe remains fully reproducible.
        static std::atomic<unsigned> instanceNoiseSequence{0};
        const unsigned instanceSeed=unsigned(std::chrono::steady_clock::now().time_since_epoch().count())
            ^ (0x9e3779b9u*(1+instanceNoiseSequence.fetch_add(1,std::memory_order_relaxed)));
#endif
        for (int i=0;i<channels;++i) {
            auto& v=voices[i];
            if (!v.solver.prepare(rate) || !v.prepareWake()) return false;
            v.outputResponse.prepare(rate);
#ifdef MKII_VINTAGE
            v.solver.enableCircuitNoise(instanceSeed+0x9e3779b9u*unsigned(i));
#endif
            v.written.store(0,std::memory_order_relaxed);
            v.completed.store(0,std::memory_order_relaxed);
            v.failed.store(0,std::memory_order_relaxed);
            v.ready.store(0,std::memory_order_relaxed);
            v.sampleRate=rate;
        }
        try {
            for (;active<channels;++active) {
                auto& v=voices[active];
                v.worker=std::thread([&v]{v.run();});
            }
        } catch (...) {
            stop();
            return false;
        }
        // Activation must not return until all actual worker threads have run
        // the circuit and reached their ready state. No host audio is used.
        for (int i=0;i<active;++i) {
            auto& v=voices[i];
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(30);
            while(v.ready.load(std::memory_order_acquire)==0 &&
                  std::chrono::steady_clock::now()<deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            if(v.ready.load(std::memory_order_acquire)!=1) {stop();return false;}
        }
        return true;
    }

    void stop() {
        for (int i=0;i<active;++i) {
            auto& published=voices[i].written;
            published.store(stopSignal,std::memory_order_release);
            voices[i].wake();
        }
        for (int i=0;i<active;++i)
            if (voices[i].worker.joinable()) voices[i].worker.join();
        active=0;
        position=0;
        underruns=0;
        maxRequiredDelay=0;
        meters={};
    }

    bool process(float* const* channels,int count,Controls settings,bool waitForRender=false,bool dry=false) {
        if (active==0 || count<=0) return false;
        bool complete=true;
        std::array<double,2> inputEnergy{},outputEnergy{};
        meters={};
        // Chunk big offline blocks so their size cannot exhaust the ring.
        for (int offset=0;offset<count;) {
            const int frames=std::min(count-offset,512);
            for (int c=0;c<active;++c) {
                auto& v=voices[c];
                if (waitForRender) {
                    while (position+frames-v.completed.load(std::memory_order_acquire)>capacity)
                        std::this_thread::sleep_for(std::chrono::microseconds(50));
                }
                if (position+frames-v.completed.load(std::memory_order_acquire)>capacity) {
                    for (int k=0;k<active;++k) std::fill_n(channels[k]+offset,count-offset,0.0f);
                    underruns+=count-offset;
                    return false;
                }
                for (int i=0;i<frames;++i) {
                    auto& sample=v.input[(position+i)&(capacity-1)];
                    sample={channels[c][offset+i],settings};
                }
            }
            for (int c=0;c<active;++c) {
                auto& published=voices[c].written;
                published.store(position+frames,std::memory_order_release);
                voices[c].wake();
            }
            for (int c=0;c<active;++c) {
                auto& v=voices[c];
                const auto need=position+frames>delay ? position+frames-delay : 0;
                if (waitForRender) {
                    while (v.completed.load(std::memory_order_acquire)<need)
                        std::this_thread::sleep_for(std::chrono::microseconds(50));
                }
                // A host may deliver startup/anticipative blocks back-to-back.
                // Only wait when the output deadline has actually been reached
                // and the worker has not published the required samples.
                // Experimental bounded deadline recovery; circuit is unchanged.
                if (!waitForRender && !dry && v.completed.load(std::memory_order_acquire)<need) {
                    const auto deadline=std::chrono::steady_clock::now()+
                        std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                            std::chrono::duration<double>(double(frames)/v.sampleRate));
                    while (v.completed.load(std::memory_order_acquire)<need &&
                           std::chrono::steady_clock::now()<deadline)
                        std::this_thread::yield();
                }
                const auto available=v.completed.load(std::memory_order_acquire);
                if (!waitForRender)
                    maxRequiredDelay=std::max(maxRequiredDelay,position+frames-available);
                for (int i=0;i<frames;++i) {
                    if (position+i<delay) {
                        channels[c][offset+i]=0;
                        continue;
                    }
                    const auto index=position+i-delay;
                    const auto input=v.input[index&(capacity-1)].value;
                    if (dry) {
                        channels[c][offset+i]=input;
                    } else if (index>=available) {
                        // Maintain timeline and latency on an isolated miss.
                        channels[c][offset+i]=input;
                        ++underruns;
                        complete=false;
                    } else {
                        const auto& sample=v.output[index&(capacity-1)];
                        channels[c][offset+i]=sample.value;
                        meters.gainReductionDb=std::max(meters.gainReductionDb,sample.gainReductionDb);
                        meters.aboveThreshold|=sample.aboveThreshold;
                    }
                    const double output=channels[c][offset+i];
                    inputEnergy[c]+=static_cast<double>(input)*input;
                    outputEnergy[c]+=output*output;
                }
            }
            position+=frames;
            offset+=frames;
        }
        meters.inputMeanSquare=static_cast<float>(*std::max_element(inputEnergy.begin(),inputEnergy.end())/count);
        meters.outputMeanSquare=static_cast<float>(*std::max_element(outputEnergy.begin(),outputEnergy.end())/count);
        return complete;
    }

    std::uint64_t missedSamples() const {return underruns;}
    std::uint64_t requiredDelaySamples() const {return maxRequiredDelay;}
    unsigned failedSolves() const {
        unsigned count=0;
        for (int i=0;i<active;++i) count+=voices[i].failed.load(std::memory_order_relaxed);
        return count;
    }
    MeterReadings readMeters() const {return meters;}

private:
    static constexpr auto stopSignal=std::numeric_limits<std::uint64_t>::max();
    struct Input {float value=0;Controls settings;};
    struct Output {float value=0,gainReductionDb=0;bool aboveThreshold=false;};
    struct Voice {
        ~Voice() {
#ifdef _WIN32
            if (event) CloseHandle(event);
#endif
        }
        bool prepareWake() {
#ifdef _WIN32
            if (!event) event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
            return event!=nullptr;
#else
            return true;
#endif
        }
        void wake() {
#ifdef _WIN32
            SetEvent(event);
#endif
        }
        void waitForInput() {
#ifdef _WIN32
            // Bounded idle wait: stay responsive even before the first host block.
            WaitForSingleObject(event,1);
#else
            std::this_thread::sleep_for(std::chrono::microseconds(75));
#endif
        }
        void run() {
#ifdef _WIN32
            SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
#endif
            // Prime on the actual audio worker, not the host callback.
            // Exercise the nonlinear path, then settle at zero gain reduction.
            const double rate=sampleRate;
            constexpr double threshold=0.2, ratio=4, makeup=0;
#ifndef MKII_VINTAGE
            double amplitude=0.05;
            for(int i=0;i<int(rate*0.35);++i) {
                if(written.load(std::memory_order_relaxed)==stopSignal)return;
                if(i%256==0) amplitude=std::clamp(amplitude*std::pow(10.0,(10.0-solver.gainReductionDb())/80.0),0.01,0.95);
                const double t=double(i)/rate;
                outputResponse.process(solver.step(amplitude*std::sin(2*std::numbers::pi*1000*t),threshold,ratio,makeup));
            }
            for(int i=0;i<int(rate*2.0);++i) {
                if(written.load(std::memory_order_relaxed)==stopSignal)return;
                outputResponse.process(solver.step(0,threshold,ratio,makeup));
                if(i>int(rate*.1) && solver.gainReductionDb()<0.001 && !solver.aboveThreshold())break;
            }
            // Retain initialized numerical resources but restore the canonical
            // quiescent circuit state for deterministic first-sample parity.
            if(!solver.prepare(rate)) {ready.store(-1,std::memory_order_release);return;}
            outputResponse.prepare(rate);
#endif
            for(int i=0;i<512;++i) outputResponse.process(solver.step(0,threshold,ratio,makeup));
            if(solver.failures()!=0) {ready.store(-1,std::memory_order_release);return;}
            ready.store(1,std::memory_order_release);
            std::uint64_t next=0;
            while (true) {
                const auto published=written.load(std::memory_order_acquire);
                if (published==stopSignal) return;
                if (published==next) {
                    waitForInput();
                    continue;
                }
                const auto end=std::min(next+8,published);
                for (;next<end;++next) {
                    const auto& s=input[next&(capacity-1)];
                    const auto& k=s.settings;
                    const auto wet=solver.step(s.value,k.threshold,k.ratio,k.makeup);
#ifdef MKII_VINTAGE
                    // The solver result has the exact FIR delay; publish
                    // against the original input index, not processing index.
                    // Existing host reserve accounts for the lookahead.
                    if(next<RateBridge::latency)continue;
                    auto& out=output[(next-RateBridge::latency)&(capacity-1)];
#else
                    auto& out=output[next&(capacity-1)];
#endif
                    out.value=static_cast<float>(outputResponse.process(wet));
                    out.gainReductionDb=static_cast<float>(solver.gainReductionDb());
                    out.aboveThreshold=solver.aboveThreshold();
                }
                failed.store(solver.failures(),std::memory_order_relaxed);
#ifdef MKII_VINTAGE
                completed.store(next>RateBridge::latency?next-RateBridge::latency:0,std::memory_order_release);
#else
                completed.store(next,std::memory_order_release);
#endif
            }
        }
        std::atomic<int> ready{0};
        double sampleRate=44100;
#ifdef MKII_VINTAGE
        RateBridge solver;
#else
        Solver solver;
#endif
        OutputResponse outputResponse;
        std::array<Input,capacity> input{};
        std::array<Output,capacity> output{};
        alignas(64) std::atomic<std::uint64_t> written{0};
        alignas(64) std::atomic<std::uint64_t> completed{0};
        std::atomic<unsigned> failed{0};
        std::thread worker;
#ifdef _WIN32
        HANDLE event=nullptr;
#endif
    };
    std::array<Voice,2> voices;
    int active=0;
    std::uint64_t position=0,underruns=0,delay=latency,maxRequiredDelay=0;
    MeterReadings meters;
};
}

