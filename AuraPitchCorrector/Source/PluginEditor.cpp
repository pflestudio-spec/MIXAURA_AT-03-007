#include "PluginEditor.h"
using namespace AuraUI;

AuraEditor::AuraEditor(AuraAudioProcessor& p):AudioProcessorEditor(&p),proc(p)
{
    setLookAndFeel(&look); setResizable(true,true); setResizeLimits(900,560,1600,1000); setSize(1180,740);
    keyBox.addItemList({"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"},1);
    scaleBox.addItemList({"Maior","Menor"},1);
    presetBox.addItemList({"Vocal Natural","Vocal Tight","Trap Modern","Funk Atual","Rap Lock","R&B Smooth","Hyperpop","Robotic Hard","Melodic Flow","Female Air","Deep Voice","Live Safe"},1);
    addAndMakeVisible(keyBox); addAndMakeVisible(scaleBox); addAndMakeVisible(presetBox);
    for(auto* s:{&intelligence,&correction,&naturalness}) styleSlider(*s,false);
    for(auto* s:{&variation,&transition,&fine,&speed}) styleSlider(*s,true);
    auto add=[this](juce::Component& c){addAndMakeVisible(c);};
    add(autoButton);add(manualButton);add(resetButton);add(snapButton);add(analysisButton);add(musicalButton);add(expressionButton);
    add(status);add(detected);add(corrected);
    status.setText("PRONTO • AGUARDANDO ÁUDIO",juce::dontSendNotification);
    status.setColour(juce::Label::textColourId,green); detected.setColour(juce::Label::textColourId,purpleBright); corrected.setColour(juce::Label::textColourId,gold);
    keyAttachment=std::make_unique<ComboAttachment>(proc.apvts,"key",keyBox);
    scaleAttachment=std::make_unique<ComboAttachment>(proc.apvts,"scale",scaleBox);
    intAttachment=std::make_unique<SliderAttachment>(proc.apvts,"intelligence",intelligence);
    corAttachment=std::make_unique<SliderAttachment>(proc.apvts,"correction",correction);
    natAttachment=std::make_unique<SliderAttachment>(proc.apvts,"naturalness",naturalness);
    varAttachment=std::make_unique<SliderAttachment>(proc.apvts,"variation",variation);
    transAttachment=std::make_unique<SliderAttachment>(proc.apvts,"transition",transition);
    fineAttachment=std::make_unique<SliderAttachment>(proc.apvts,"fine",fine);
    speedAttachment=std::make_unique<SliderAttachment>(proc.apvts,"speed",speed);
    presetBox.onChange=[this]{proc.applyPreset(presetBox.getSelectedId()-1);};
    auto setParam=[this](const char* id,float value)
    {
        if(auto* v=proc.apvts.getParameter(id))
            v->setValueNotifyingHost(v->convertTo0to1(value));
    };
    autoButton.onClick=[setParam]{setParam("automatic",1.0f);};
    manualButton.onClick=[setParam]{setParam("automatic",0.0f);};
    snapButton.onClick=[setParam]{setParam("correction",1.0f);setParam("fine",1.0f);};
    analysisButton.onClick=[setParam]{setParam("intelligence",0.95f);setParam("naturalness",0.92f);};
    musicalButton.onClick=[setParam]{setParam("naturalness",0.98f);setParam("variation",0.90f);setParam("transition",0.92f);setParam("speed",0.45f);};
    expressionButton.onClick=[setParam]{setParam("variation",1.0f);setParam("naturalness",1.0f);setParam("speed",0.35f);};
    resetButton.onClick=[this]{
        const char* ids[]={"intelligence","correction","naturalness","variation","transition","fine","speed"};
        const float vals[]={.85f,.70f,.95f,.75f,.80f,.90f,.60f};
        for(int i=0;i<7;++i)if(auto* v=proc.apvts.getParameter(ids[i]))v->setValueNotifyingHost(v->convertTo0to1(vals[i]));
    };
    startTimerHz(24);
}
AuraEditor::~AuraEditor(){stopTimer();setLookAndFeel(nullptr);}
void AuraEditor::styleSlider(juce::Slider& s,bool rotary)
{
    s.setSliderStyle(rotary?juce::Slider::RotaryHorizontalVerticalDrag:juce::Slider::LinearBar);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow,false,58,18);s.setRange(0.0,1.0,0.001);
    s.setColour(juce::Slider::rotarySliderFillColourId,purple);s.setColour(juce::Slider::thumbColourId,gold);
    s.setColour(juce::Slider::trackColourId,gold);s.setColour(juce::Slider::textBoxTextColourId,white);
    s.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);addAndMakeVisible(s);
}
void AuraEditor::addLabel(juce::Label& l,const juce::String& t){l.setText(t,juce::dontSendNotification);}
void AuraEditor::timerCallback()
{
    const float d=proc.detectedMidi.load(std::memory_order_relaxed),c=proc.correctedMidi.load(std::memory_order_relaxed);
    detected.setText(d>0?("ORIGINAL  "+juce::String(d,1)+" MIDI"):"ORIGINAL  —",juce::dontSendNotification);
    corrected.setText(c>0?("CORRIGIDA  "+juce::String(c,1)+" MIDI"):"CORRIGIDA  —",juce::dontSendNotification);
    status.setText(proc.voiceDetected.load()?"SINAL VOCAL DETECTADO":"SEM VOZ / AGUARDANDO SINAL",juce::dontSendNotification);
    originalHistory.push_back(d);correctedHistory.push_back(c);
    if(originalHistory.size()>240){originalHistory.erase(originalHistory.begin());correctedHistory.erase(correctedHistory.begin());}
    repaint();
}
void AuraEditor::paint(juce::Graphics& g)
{
    auto b=getLocalBounds().toFloat();g.fillAll(bg);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff20122e),0,b.getBottom(),bg,b.getRight(),0,false));g.fillRect(b);
    g.setColour(gold.withAlpha(.8f));g.drawRoundedRectangle(b.reduced(5),18,2);
    g.setColour(juce::Colour(0xff101018));g.fillRoundedRectangle(16,14,getWidth()-32,112,18);
    g.setColour(gold);g.setFont(juce::Font(18,juce::Font::bold));g.drawText("MIX AURA",28,24,260,24,juce::Justification::centredLeft);
    g.setFont(juce::Font(48,juce::Font::bold));g.drawText("AURA",245,43,300,56,juce::Justification::centredLeft);
    g.setFont(juce::Font(17));g.drawText("PITCH CORRECTOR",250,94,280,22,juce::Justification::centredLeft);
    g.setColour(purpleBright);g.drawLine(545,28,545,112,2);g.setColour(gold);g.setFont(juce::Font(16,juce::Font::bold));
    g.drawText("AFINA COM INTELIGÊNCIA, PRESERVA SUA VOZ!",565,48,390,30,juce::Justification::centredLeft);
    const int top=140;g.setColour(panel);g.fillRoundedRectangle(16,top,getWidth()-32,104,15);
    g.setColour(goldDim);g.drawRoundedRectangle(16,top,getWidth()-32,104,15,1);
    g.setColour(white);g.setFont(juce::Font(12.0f,juce::Font::bold));
    g.drawText("TONALIDADE",34,146,140,18,juce::Justification::centred);g.drawText("ESCALA",194,146,140,18,juce::Justification::centred);
    g.drawText("INTELIGÊNCIA  "+juce::String(juce::roundToInt(intelligence.getValue()*100))+"%",355,143,145,18,juce::Justification::centred);
    g.drawText("CORREÇÃO  "+juce::String(juce::roundToInt(correction.getValue()*100))+"%",520,143,145,18,juce::Justification::centred);
    g.drawText("NATURALIDADE  "+juce::String(juce::roundToInt(naturalness.getValue()*100))+"%",685,143,145,18,juce::Justification::centred);
    auto graph=juce::Rectangle<float>(18,258,(float)getWidth()*.72f,(float)getHeight()*.53f);
    g.setColour(juce::Colour(0xff090c14));g.fillRoundedRectangle(graph,12);g.setColour(gold.withAlpha(.45f));g.drawRoundedRectangle(graph,12,1.2f);
    const float left=graph.getX()+66,right=graph.getRight()-12,topY=graph.getY()+18,bottom=graph.getBottom()-28;
    g.setColour(juce::Colours::white.withAlpha(.08f));
    for(int i=0;i<=12;++i)g.drawHorizontalLine((int)(topY+(bottom-topY)*i/12.0f),left,right);
    for(int i=0;i<=16;++i)g.drawVerticalLine((int)(left+(right-left)*i/16.0f),topY,bottom);
    const char* notes[]={"C5","B4","A4","G4","F4","E4","D4","C4"};g.setFont(12);g.setColour(white);
    for(int i=0;i<8;++i)g.drawText(notes[i],graph.getX()+8,(int)(topY+i*(bottom-topY)/8),48,18,juce::Justification::centred);
    g.setColour(purple);g.fillEllipse(right-220,graph.getY()+12,10,10);g.setColour(white);
    g.drawText("Voz Original",right-205,graph.getY()+7,90,20,juce::Justification::centredLeft);
    g.setColour(gold);g.fillEllipse(right-108,graph.getY()+12,10,10);g.drawText("Corrigida",right-93,graph.getY()+7,80,20,juce::Justification::centredLeft);
    if(!originalHistory.empty())
    {
        auto yFor=[&](float midi){return juce::jlimit(topY,bottom,bottom-(midi-60.0f)*(bottom-topY)/12.0f);};
        juce::Path rawPath,correctedPath;bool rawStarted=false,correctedStarted=false;
        for(size_t i=0;i<originalHistory.size();++i)
        {
            const float x=left+(right-left)*(float)i/(float)juce::jmax((size_t)1,originalHistory.size()-1);
            if(originalHistory[i]>0.0f){if(!rawStarted){rawPath.startNewSubPath(x,yFor(originalHistory[i]));rawStarted=true;}else rawPath.lineTo(x,yFor(originalHistory[i]));}else rawStarted=false;
            if(correctedHistory[i]>0.0f){if(!correctedStarted){correctedPath.startNewSubPath(x,yFor(correctedHistory[i]));correctedStarted=true;}else correctedPath.lineTo(x,yFor(correctedHistory[i]));}else correctedStarted=false;
        }
        g.setColour(purple);g.strokePath(rawPath,juce::PathStrokeType(2.0f));g.setColour(gold);g.strokePath(correctedPath,juce::PathStrokeType(2.4f));
    }
    auto side=juce::Rectangle<float>(graph.getRight()+10,graph.getY(),getWidth()-graph.getRight()-28,graph.getHeight());
    g.setColour(panel);g.fillRoundedRectangle(side,12);g.setColour(goldDim);g.drawRoundedRectangle(side,12,1);
    g.setColour(gold);g.setFont(juce::Font(16.0f,juce::Font::bold));g.drawText("CONTROLE AVANÇADO",side.getX()+14,side.getY()+12,side.getWidth()-24,24,juce::Justification::centredLeft);
    g.setColour(white);g.setFont(12);
    g.drawText("VARIAÇÃO • preserva vibrato",side.getX()+14,side.getY()+58,side.getWidth()-20,20,juce::Justification::centredLeft);
    g.drawText("TRANSIÇÃO • suaviza notas",side.getX()+14,side.getY()+145,side.getWidth()-20,20,juce::Justification::centredLeft);
    g.drawText("AJUSTE FINO • precisão",side.getX()+14,side.getY()+232,side.getWidth()-20,20,juce::Justification::centredLeft);
    g.drawText("VELOCIDADE • tempo",side.getX()+14,side.getY()+319,side.getWidth()-20,20,juce::Justification::centredLeft);
    g.setColour(gold);g.setFont(13);g.drawText("MODO DE OPERAÇÃO",20,getHeight()-112,210,22,juce::Justification::centredLeft);
    g.setColour(gold.withAlpha(.7f));g.drawLine(18,getHeight()-119,getWidth()-18,getHeight()-119,1.2f);
}
void AuraEditor::resized()
{
    const int w=getWidth(),h=getHeight();presetBox.setBounds(w-340,48,300,42);
    keyBox.setBounds(34,170,140,38);scaleBox.setBounds(194,170,140,38);
    intelligence.setBounds(355,160,145,70);correction.setBounds(520,160,145,70);naturalness.setBounds(685,160,145,70);
    const int gx=18,gy=258,gw=(int)(w*.72f),gh=(int)(h*.53f);juce::ignoreUnused(gh);
    variation.setBounds(gx+gw+30,gy+65,w-gx-gw-75,75);transition.setBounds(gx+gw+30,gy+152,w-gx-gw-75,75);
    fine.setBounds(gx+gw+30,gy+239,w-gx-gw-75,75);speed.setBounds(gx+gw+30,gy+326,w-gx-gw-75,75);
    autoButton.setBounds(28,h-91,150,54);manualButton.setBounds(190,h-91,165,54);
    snapButton.setBounds(390,h-91,130,54);analysisButton.setBounds(526,h-91,145,54);
    musicalButton.setBounds(677,h-91,135,54);expressionButton.setBounds(818,h-91,160,54);resetButton.setBounds(w-150,h-91,115,54);
    status.setBounds(28,112,310,22);detected.setBounds(350,112,190,22);corrected.setBounds(550,112,190,22);
}
