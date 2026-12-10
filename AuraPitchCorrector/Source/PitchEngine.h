#pragma once
#include <JuceHeader.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <signalsmith-stretch.h>

struct AuraParams
{
    int key = 0;
    bool minor = false;
    float intelligence = 0.85f;
    float correction = 0.70f;
    float naturalness = 0.95f;
    float variation = 0.75f;
    float transition = 0.80f;
    float fine = 0.90f;
    float speed = 0.60f;
    bool automatic = true;
    bool formantPreserve = true;
};

class PitchEngine
{
public:
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void process(juce::AudioBuffer<float>& buffer, const AuraParams& p);
    float detectedMidi() const noexcept { return detectedMidiValue; }
    float correctedMidi() const noexcept { return correctedMidiValue; }
    int latencySamples() const noexcept { return latency; }
private:
    float detectYin(const float* x, int n, float& confidence) noexcept;
    int nearestScaleNote(float midi, const AuraParams& p) const noexcept;
    void updatePitch(const AuraParams& p) noexcept;
    static constexpr int windowSize = 4096;
    static constexpr int hopSize = 256;
    double sr = 44100.0;
    int maxBlockSize = 512, latency = 0, ringWrite = 0, samplesSinceAnalysis = 0;
    std::vector<float> ring, monoFrame, difference, cumulative;
    juce::AudioBuffer<float> inputScratch, outputScratch;
    signalsmith::stretch::SignalsmithStretch<float> stretcher;
    float detectedMidiValue = 0.0f, correctedMidiValue = 0.0f;
    float targetMidi = -1.0f, correctionSemitones = 0.0f, confidenceValue = 0.0f;
    float currentF0 = 0.0f;
};
