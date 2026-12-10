#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

namespace AuraUI
{
    static const juce::Colour bg{0xff07070b}, panel{0xff11111a}, gold{0xffffc85a},
        goldDim{0xff8c6426}, purple{0xff9b42ff}, purpleBright{0xffc58aff},
        green{0xff48e58a}, white{0xfff5f1e9};
}

class AuraEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AuraEditor(AuraAudioProcessor&);
    ~AuraEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void styleSlider(juce::Slider&, bool rotary);
    void addLabel(juce::Label&, const juce::String&);
    AuraAudioProcessor& proc;
    juce::LookAndFeel_V4 look;
    juce::ComboBox keyBox, scaleBox, presetBox;
    juce::Slider intelligence, correction, naturalness, variation, transition, fine, speed;
    juce::TextButton autoButton{"AUTOMÁTICO"}, manualButton{"EDIÇÃO MANUAL"}, resetButton{"RESET"};
    juce::TextButton snapButton{"SNAP À ESCALA"}, analysisButton{"ANÁLISE INTELIGENTE"},
        musicalButton{"CORREÇÃO MUSICAL"}, expressionButton{"PRESERVAR EXPRESSÃO"};
    juce::Label status, detected, corrected;
    using SliderAttachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment=juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<ComboAttachment> keyAttachment,scaleAttachment;
    std::unique_ptr<SliderAttachment> intAttachment,corAttachment,natAttachment,varAttachment,
        transAttachment,fineAttachment,speedAttachment;
    std::vector<float> originalHistory, correctedHistory;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AuraEditor)
};
