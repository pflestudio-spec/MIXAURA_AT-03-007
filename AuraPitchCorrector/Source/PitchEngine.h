#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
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
    void process(juce::AudioBuffer<float>& buffer, const AuraParams& p, bool bypass = false);
    float detectedMidi() const noexcept { return detectedMidiValue; }
    float correctedMidi() const noexcept { return correctedMidiValue; }
    int latencySamples() const noexcept { return latency; }

private:
    float detectYin(const float* x, int n, float& confidence) noexcept;
    int nearestScaleNote(float midi, const AuraParams& p) const noexcept;
    void updatePitch(const AuraParams& p) noexcept;

    int windowSize = 2048;
    int hopSize = 128;
    double sr = 44100.0;
    double analysisSr = 22050.0;
    int analysisDecimation = 2;
    int decimationCounter = 0;
    int maxBlockSize = 512;
    int latency = 0;
    int ringWrite = 0;
    int samplesSinceAnalysis = 0;
    int dryDelaySize = 1;
    std::int64_t dryWrite = 0;
    float analysisFilterState = 0.0f;
    float analysisFilterCoeff = 1.0f;
    float bypassMix = 0.0f;
    float bypassCoeff = 0.0f;
    float centreMidi = 0.0f;
    float targetMidi = -1.0f;
    float correctionSemitones = 0.0f;
    float detectedMidiValue = 0.0f;
    float correctedMidiValue = 0.0f;
    float confidenceValue = 0.0f;
    float currentF0 = 0.0f;
    int targetCandidate = -1;
    int candidateFrames = 0;
    int unvoicedFrames = 0;

    std::vector<float> ring, monoFrame, difference, cumulative;
    std::vector<float> dryDelayLeft, dryDelayRight;
    juce::AudioBuffer<float> inputScratch, outputScratch;
    signalsmith::stretch::SignalsmithStretch<float> stretcher;
};
