#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "FactoryPresets.hpp"
#include <cmath>
#include <iostream>
#include <memory>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static juce::RangedAudioParameter* param(juce::AudioProcessor& processor,const char* id) {
    for (auto* p:processor.getParameters())
        if (auto* q=dynamic_cast<juce::RangedAudioParameter*>(p); q && q->paramID==id) return q;
    return nullptr;
}
static float value(juce::AudioProcessor& p,const char* id) {
    auto* q=param(p,id); return q?q->convertFrom0to1(q->getValue()):NAN;
}
static bool close(float a,float b,float tolerance) {return std::abs(a-b)<tolerance;}
int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
    if (!processor) return 2;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorIfNeeded());
    if (!editor || editor->getWidth()!=690 || editor->getHeight()!=328) return 3;
    auto* combo=dynamic_cast<juce::ComboBox*>(editor->findChildWithID("factoryPresets"));
    auto* target=dynamic_cast<juce::Label*>(editor->findChildWithID("presetTarget"));
    if (!combo || !target || !editor->findChildWithID("presetAbout") || combo->getNumItems()!=30) return 4;
    // Preserve pre-existing option flags; preset load should not change them.
    param(*processor,"noise")->setValueNotifyingHost(1.0f);
    param(*processor,"power")->setValueNotifyingHost(0.0f);
    for (std::size_t i=0;i<mkii::presets::bank.size();++i) {
        const auto& p=mkii::presets::bank[i];
        combo->setSelectedId(static_cast<int>(i)+1,juce::sendNotificationSync);
        const bool ok=close(value(*processor,"threshold"),p.threshold,0.00051f)
            && close(value(*processor,"ratio"),p.ratio,0.0051f)
            && close(value(*processor,"output"),p.makeup,0.051f)
            && close(value(*processor,"mix"),100.0f,0.051f)
            && close(value(*processor,"power"),0.0f,0.01f)
            && close(value(*processor,"noise"),1.0f,0.01f)
            && target->getText().contains("dB GR");
        std::cout<<p.name<<": "<<(ok?"PASS":"FAIL")<<" "<<target->getText()<<std::endl;
        if (!ok) return 5;
    }
    param(*processor,"noise")->setValueNotifyingHost(0.0f);
    param(*processor,"power")->setValueNotifyingHost(1.0f);
    combo->setSelectedId(1,juce::sendNotificationSync);
    juce::MemoryBlock state;
    processor->getStateInformation(state);
    combo->setSelectedId(30,juce::sendNotificationSync);
    editor.reset();
    processor->setStateInformation(state.getData(),static_cast<int>(state.getSize()));
    editor.reset(processor->createEditorIfNeeded());
    combo=dynamic_cast<juce::ComboBox*>(editor->findChildWithID("factoryPresets"));
    if (!combo || combo->getSelectedId()!=1) return 6;
    auto image=editor->createComponentSnapshot(editor->getLocalBounds(),true,2.0f);
    auto file=juce::File::getCurrentWorkingDirectory().getChildFile("160-MKII-presets.png");
    juce::FileOutputStream output(file);
    if (!output.openedOk() || !juce::PNGImageFormat().writeImageToStream(image,output)) return 7;
    std::cout<<"All 30 presets + state recall passed."<<std::endl;
    return 0;
}
