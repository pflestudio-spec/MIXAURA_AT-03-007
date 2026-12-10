#include "LicenseOverlay.h"

using namespace juce;

LicenseOverlay::LicenseOverlay (AutoTune007Processor& p) : processor (p)
{
    title.setText ("MIXAURA", dontSendNotification);
    title.setJustificationType (Justification::centred);
    title.setFont (Font (FontOptions (30.0f, Font::bold)));
    title.setColour (Label::textColourId, Colour (0xffffc45e));
    addAndMakeVisible (title);

    subtitle.setText ("ATIVAÇÃO DO PLUGIN", dontSendNotification);
    subtitle.setJustificationType (Justification::centred);
    subtitle.setColour (Label::textColourId, Colours::white.withAlpha (0.82f));
    addAndMakeVisible (subtitle);

    emailLabel.setText ("E-MAIL", dontSendNotification);
    emailLabel.setColour (Label::textColourId, Colours::white);
    addAndMakeVisible (emailLabel);
    emailInput.setTextToShowWhenEmpty ("seuemail@gmail.com", Colours::grey);
    emailInput.setInputRestrictions (254, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789@._+-");
    addAndMakeVisible (emailInput);

    codeLabel.setText ("CÓDIGO RECEBIDO", dontSendNotification);
    codeLabel.setColour (Label::textColourId, Colours::white);
    addAndMakeVisible (codeLabel);
    codeInput.setTextToShowWhenEmpty ("MA-XXXX-XXXX-XXXX-XXXX", Colours::grey);
    codeInput.setInputRestrictions (40, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-");
    addAndMakeVisible (codeInput);

    requestButton.onClick = [this]
    {
        processor.getLicenseManager().requestCode (emailInput.getText());
        refresh();
    };
    checkButton.onClick = [this]
    {
        processor.getLicenseManager().checkBuyerCode (emailInput.getText(), codeInput.getText());
        refresh();
    };
    activateButton.onClick = [this]
    {
        processor.getLicenseManager().activateBuyer (emailInput.getText(), codeInput.getText());
        refresh();
    };
    ownerPasswordLabel.setText ("SENHA MESTRA DO PROPRIETÁRIO", dontSendNotification);
    ownerPasswordLabel.setColour (Label::textColourId, Colours::white);
    addAndMakeVisible (ownerPasswordLabel);
    ownerPasswordInput.setPasswordCharacter ('*');
    ownerPasswordInput.setTextToShowWhenEmpty ("Senha mestra cadastrada no Zite", Colours::grey);
    ownerPasswordInput.setInputRestrictions (200);
    addAndMakeVisible (ownerPasswordInput);

    ownerButton.onClick = [this]
    {
        processor.getLicenseManager().activateOwner (emailInput.getText(), ownerPasswordInput.getText());
        ownerPasswordInput.clear();
        refresh();
    };
    for (auto* component : { (Component*) &requestButton, (Component*) &checkButton, (Component*) &activateButton, (Component*) &ownerButton })
        addAndMakeVisible (component);

    statusLabel.setJustificationType (Justification::centred);
    statusLabel.setColour (Label::textColourId, Colour (0xffffd98b));
    statusLabel.setFont (Font (FontOptions (13.0f)));
    addAndMakeVisible (statusLabel);
    refresh();
}

void LicenseOverlay::refresh()
{
    lastStatus = processor.getLicenseManager().getStatus();
    statusLabel.setText (lastStatus, dontSendNotification);
    const bool busy = processor.getLicenseManager().isBusy();
    requestButton.setEnabled (! busy);
    checkButton.setEnabled (! busy);
    activateButton.setEnabled (! busy);
    ownerButton.setEnabled (! busy);
}

void LicenseOverlay::paint (Graphics& g)
{
    g.fillAll (Colour (0xf0080810));
    auto card = getLocalBounds().toFloat().reduced (juce::jmax (18.0f, getWidth() * 0.08f));
    card.setHeight (juce::jmin (card.getHeight(), 485.0f));
    card.setCentre (getLocalBounds().toFloat().getCentre());
    g.setColour (Colour (0xff11121b));
    g.fillRoundedRectangle (card, 18.0f);
    g.setColour (Colour (0xffffbd4a).withAlpha (0.85f));
    g.drawRoundedRectangle (card, 18.0f, 1.5f);
    g.setColour (Colour (0xffffbd4a).withAlpha (0.12f));
    g.fillRoundedRectangle (card.removeFromTop (5.0f), 2.0f);
}

void LicenseOverlay::resized()
{
    auto area = getLocalBounds().withSizeKeepingCentre (juce::jmin (500, getWidth() - 32), juce::jmin (485, getHeight() - 32));
    area.reduce (28, 20);
    title.setBounds (area.removeFromTop (42));
    subtitle.setBounds (area.removeFromTop (25));
    area.removeFromTop (15);
    emailLabel.setBounds (area.removeFromTop (20));
    emailInput.setBounds (area.removeFromTop (34));
    area.removeFromTop (9);
    requestButton.setBounds (area.removeFromTop (34));
    area.removeFromTop (12);
    codeLabel.setBounds (area.removeFromTop (20));
    codeInput.setBounds (area.removeFromTop (34));
    area.removeFromTop (8);
    auto actionRow = area.removeFromTop (36);
    checkButton.setBounds (actionRow.removeFromLeft (actionRow.getWidth() / 2 - 4));
    actionRow.removeFromLeft (8);
    activateButton.setBounds (actionRow);
    area.removeFromTop (10);
    statusLabel.setBounds (area.removeFromTop (30));
    area.removeFromTop (5);
    ownerPasswordLabel.setBounds (area.removeFromTop (20));
    ownerPasswordInput.setBounds (area.removeFromTop (34));
    area.removeFromTop (8);
    ownerButton.setBounds (area.removeFromTop (36));
}
