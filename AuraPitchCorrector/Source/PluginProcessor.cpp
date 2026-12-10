#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <iterator>

juce::AudioProcessorValueTreeState::ParameterLayout AuraAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back(std::make_unique<AudioParameterChoice>("key","Tonalidade",StringArray{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"},0));
    p.push_back(std::make_unique<AudioParameterChoice>("scale","Escala",StringArray{"Maior","Menor"},0));
    auto pct=[&](const char* id,const char* name,float def){p.push_back(std::make_unique<AudioParameterFloat>(id,name,NormalisableRange<float>(0.0f,1.0f),def));};
    pct("intelligence","Inteligência",0.85f); pct("correction","Correção",0.70f);
    pct("naturalness","Naturalidade",0.95f); pct("variation","Variação",0.75f);
    pct("transition","Transição",0.80f); pct("fine","Ajuste Fino",0.90f); pct("speed","Velocidade",0.60f);
    p.push_back(std::make_unique<AudioParameterBool>("automatic","Automático",true));
    p.push_back(std::make_unique<AudioParameterBool>("formants","Preservar Formantes",true));
    p.push_back(std::make_unique<AudioParameterBool>("bypass","Bypass",false));
    return {p.begin(),p.end()};
}
AuraAudioProcessor::AuraAudioProcessor()
 : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                  .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
   apvts(*this,nullptr,"MIX_AURA",createLayout()) {}
bool AuraAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet(), mainOut = layouts.getMainOutputChannelSet();
    if (mainIn != mainOut) return false;
    return mainIn == juce::AudioChannelSet::mono() || mainIn == juce::AudioChannelSet::stereo();
}
void AuraAudioProcessor::prepareToPlay(double sr,int block) { engine.prepare(sr,block); setLatencySamples(engine.latencySamples()); }
void AuraAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total=buffer.getNumSamples();
    for(int ch=getTotalNumInputChannels();ch<getTotalNumOutputChannels();++ch) buffer.clear(ch,0,total);
    AuraParams p;
    p.key=(int)*apvts.getRawParameterValue("key"); p.minor=*apvts.getRawParameterValue("scale")>0.5f;
    p.intelligence=*apvts.getRawParameterValue("intelligence"); p.correction=*apvts.getRawParameterValue("correction");
    p.naturalness=*apvts.getRawParameterValue("naturalness"); p.variation=*apvts.getRawParameterValue("variation");
    p.transition=*apvts.getRawParameterValue("transition"); p.fine=*apvts.getRawParameterValue("fine");
    p.speed=*apvts.getRawParameterValue("speed"); p.automatic=*apvts.getRawParameterValue("automatic")>0.5f;
    p.formantPreserve=*apvts.getRawParameterValue("formants")>0.5f;
    const bool bypass=*apvts.getRawParameterValue("bypass")>0.5f;
    engine.process(buffer,p,bypass || !p.automatic);
    detectedMidi.store(engine.detectedMidi(),std::memory_order_relaxed);
    correctedMidi.store(engine.correctedMidi(),std::memory_order_relaxed);
    voiceDetected.store(engine.detectedMidi()>0.0f,std::memory_order_relaxed);
}
void AuraAudioProcessor::applyPreset(int index)
{
    struct Preset { float intelligence, correction, naturalness, variation, transition, fine, speed; };
    static constexpr Preset presets[] = {
        {0.95f,0.45f,0.96f,0.85f,0.85f,0.90f,0.28f},{0.92f,0.82f,0.78f,0.55f,0.55f,0.92f,0.72f},
        {0.96f,0.96f,0.35f,0.25f,0.22f,0.95f,0.94f},{0.94f,0.93f,0.42f,0.30f,0.25f,0.95f,0.90f},
        {0.92f,0.88f,0.55f,0.35f,0.35f,0.90f,0.82f},{0.96f,0.58f,0.98f,0.92f,0.95f,0.85f,0.38f},
        {0.95f,1.00f,0.15f,0.10f,0.10f,1.00f,1.00f},{0.95f,1.00f,0.05f,0.00f,0.05f,1.00f,1.00f},
        {0.94f,0.76f,0.88f,0.78f,0.75f,0.92f,0.58f},{0.90f,0.66f,0.92f,0.82f,0.82f,0.90f,0.50f},
        {0.92f,0.72f,0.90f,0.75f,0.80f,0.90f,0.58f},{0.95f,0.62f,0.94f,0.80f,0.90f,0.90f,0.48f}
    };
    const int i=juce::jlimit(0,(int)std::size(presets)-1,index);
    const char* ids[]={"intelligence","correction","naturalness","variation","transition","fine","speed"};
    const float values[]={presets[i].intelligence,presets[i].correction,presets[i].naturalness,presets[i].variation,presets[i].transition,presets[i].fine,presets[i].speed};
    for(int n=0;n<7;++n) if(auto* param=apvts.getParameter(ids[n])) param->setValueNotifyingHost(param->convertTo0to1(values[n]));
}
void AuraAudioProcessor::getStateInformation(juce::MemoryBlock& dest) { if(auto xml=apvts.copyState().createXml()) copyXmlToBinary(*xml,dest); }
void AuraAudioProcessor::setStateInformation(const void* data,int size) { if(auto xml=getXmlFromBinary(data,size)) apvts.replaceState(juce::ValueTree::fromXml(*xml)); }
juce::AudioProcessorEditor* AuraAudioProcessor::createEditor(){return new AuraEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new AuraAudioProcessor();}
