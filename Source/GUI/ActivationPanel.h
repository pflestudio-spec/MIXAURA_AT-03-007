#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Licensing/RemoteLicenseClient.h"

class ActivationPanel final : public juce::Component,
                              private juce::ChangeListener
{
public:
    explicit ActivationPanel (RemoteLicenseClient& licenseClient);
    ~ActivationPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void setStatus (const juce::String& message, juce::Colour colour);

    RemoteLicenseClient& license;
    juce::Label heading, subheading, identityLabel, instructions, status;
    juce::TextEditor keyField;
    juce::TextButton activateButton { "ATIVAR LICENÇA" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ActivationPanel)
};
