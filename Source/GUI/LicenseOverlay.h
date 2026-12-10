#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"

class LicenseOverlay : public juce::Component
{
public:
    explicit LicenseOverlay (AutoTune007Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    AutoTune007Processor& processor;
    juce::Label title, subtitle, emailLabel, codeLabel, ownerPasswordLabel, statusLabel;
    juce::TextEditor emailInput, codeInput, ownerPasswordInput;
    juce::TextButton requestButton { "ENVIAR CÓDIGO POR E-MAIL" };
    juce::TextButton checkButton { "TESTAR CHAVE" };
    juce::TextButton activateButton { "ATIVAR LICENÇA" };
    juce::TextButton ownerButton { "ENTRAR COMO PROPRIETÁRIO" };
    juce::String lastStatus;
};
