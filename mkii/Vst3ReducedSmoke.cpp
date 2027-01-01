#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <numbers>
#include <vector>
int main(int argc,char**argv){
 if(argc!=2)return 2;
 juce::ScopedJuceInitialiser_GUI gui;
 juce::AudioPluginFormatManager formats;
 auto format=std::make_unique<juce::VST3PluginFormat>();
 juce::OwnedArray<juce::PluginDescription> descriptions;
 format->findAllTypesForFile(descriptions,juce::String::fromUTF8(argv[1]));
 if(descriptions.size()!=1)return 3;
 formats.addFormat(format.release());juce::String err;
 auto plugin=formats.createPluginInstance(*descriptions[0],44100,512,err);
 if(!plugin){std::cerr<<err<<std::endl;return 4;}
 auto editor=std::unique_ptr<juce::AudioProcessorEditor>(plugin->createEditorIfNeeded());
 if(!editor)return 5;
 auto image=editor->createComponentSnapshot(editor->getLocalBounds(),true,2.f);
 juce::FileOutputStream screenshot(juce::File::getCurrentWorkingDirectory().getChildFile("160-MKII-faceplate.png"));
 if(!screenshot.openedOk()||!juce::PNGImageFormat().writeImageToStream(image,screenshot))return 6;
 editor.reset();
 constexpr int fs=44100,n=512,blocks=512;using Clock=std::chrono::steady_clock;
 for(const auto layout:{juce::AudioChannelSet::mono(),juce::AudioChannelSet::stereo()}){
  juce::AudioProcessor::BusesLayout l;l.inputBuses.add(layout);l.outputBuses.add(layout);
  plugin->releaseResources();if(!plugin->setBusesLayout(l))return 7;
  plugin->setNonRealtime(false);plugin->prepareToPlay(fs,n);
  if(plugin->getLatencySamples()!=128){std::cerr<<"Incorrect latency "<<plugin->getLatencySamples();return 8;}
  juce::AudioBuffer<float> audio(layout.size(),n);juce::MidiBuffer midi;
  std::vector<double> elapsed;elapsed.reserve(blocks);
  double outEnergy=0;
  for(int b=0;b<blocks;++b){
   for(int c=0;c<layout.size();++c)for(int i=0;i<n;++i){
    const double t=double(b*n+i)/fs;
    const double env=b>=256?0.:(b%40<10?.55:.13); // sustained quiet-state deadline test
    audio.setSample(c,i,float(env*(.53*std::sin(2*std::numbers::pi*77*t+c)+.24*std::sin(2*std::numbers::pi*593*t)+.15*std::sin(2*std::numbers::pi*3241*t)+.08*std::sin(2*std::numbers::pi*12949*t))));
   }
   auto start=Clock::now();plugin->processBlock(audio,midi);
   elapsed.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
   for(int c=0;c<layout.size();++c)for(int i=0;i<n;++i){
    double s=audio.getSample(c,i);if(!std::isfinite(s))return 9;outEnergy+=s*s;
   }
  }
  std::sort(elapsed.begin(),elapsed.end());double avg=0;for(double m:elapsed)avg+=m;avg/=blocks;
  const double p99=elapsed[int(.99*blocks)],maximum=elapsed.back(),deadline=1000.*n/fs;
  std::cout<<"{\"channels\":"<<layout.size()<<",\"latency_samples\":"<<plugin->getLatencySamples()<<",\"average_ms\":"<<avg<<",\"p99_ms\":"<<p99<<",\"max_ms\":"<<maximum<<",\"deadline_ms\":"<<deadline<<",\"blocks_over_deadline\":"<<std::count_if(elapsed.begin(),elapsed.end(),[&](double m){return m>=deadline;})<<",\"output_energy\":"<<outEnergy<<"}"<<std::endl;
  if(outEnergy<1e-4||p99>=deadline)return 10;
 }
 plugin->releaseResources();return 0;
}
