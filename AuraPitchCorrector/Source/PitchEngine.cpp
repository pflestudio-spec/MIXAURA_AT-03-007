#include "PitchEngine.h"

void PitchEngine::prepare(double sampleRate, int maxBlock)
{
    sr = sampleRate;
    maxBlockSize = juce::jmax(64, maxBlock);
    ring.assign(windowSize, 0.0f);
    monoFrame.assign(windowSize, 0.0f);
    const int maxLag = juce::jmax(2, (int) std::ceil(sr / 45.0));
    difference.assign((size_t) maxLag + 2, 0.0f);
    cumulative.assign((size_t) maxLag + 2, 1.0f);
    inputScratch.setSize(2, maxBlockSize, false, true, true);
    outputScratch.setSize(2, maxBlockSize, false, true, true);
    stretcher.presetDefault(2, (float) sr, true);
    latency = stretcher.inputLatency() + stretcher.outputLatency();
    reset();
}
void PitchEngine::reset()
{
    std::fill(ring.begin(), ring.end(), 0.0f);
    std::fill(monoFrame.begin(), monoFrame.end(), 0.0f);
    std::fill(difference.begin(), difference.end(), 0.0f);
    std::fill(cumulative.begin(), cumulative.end(), 1.0f);
    ringWrite = samplesSinceAnalysis = 0;
    targetMidi = -1.0f;
    correctionSemitones = 0.0f;
    detectedMidiValue = correctedMidiValue = confidenceValue = currentF0 = 0.0f;
    stretcher.reset();
}
float PitchEngine::detectYin(const float* x, int n, float& confidence) noexcept
{
    const int minLag = juce::jmax(2, (int) (sr / 1100.0));
    const int maxLag = juce::jmin((int) difference.size() - 2, (int) (sr / 45.0));
    const int usable = n - maxLag - 1;
    confidence = 0.0f;
    if (usable < 512 || maxLag <= minLag) return 0.0f;
    double energy = 0.0;
    for (int i = 0; i < usable; ++i) energy += (double)x[i] * x[i];
    const float rms = (float) std::sqrt(energy / (double) usable);
    if (rms < 0.0035f) return 0.0f;
    difference[0] = 0.0f;
    cumulative[0] = 1.0f;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        double sum = 0.0;
        for (int i = 0; i < usable; ++i)
        {
            const float delta = x[i] - x[i + lag];
            sum += (double) delta * delta;
        }
        difference[(size_t)lag] = (float)sum;
    }
    double running = 0.0;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        running += difference[(size_t)lag];
        cumulative[(size_t)lag] = (float)(difference[(size_t)lag] * lag / juce::jmax(running, 1.0e-12));
    }
    int bestLag = -1;
    float best = 0.25f;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        const float value = cumulative[(size_t)lag];
        if (value < best) { best = value; bestLag = lag; if (value < 0.12f) break; }
    }
    if (bestLag < 0) return 0.0f;
    const float y0 = cumulative[(size_t)juce::jmax(minLag, bestLag - 1)];
    const float y1 = cumulative[(size_t)bestLag];
    const float y2 = cumulative[(size_t)juce::jmin(maxLag, bestLag + 1)];
    const float denominator = y0 - 2.0f*y1 + y2;
    const float offset = std::abs(denominator) > 1.0e-9f ? 0.5f*(y0-y2)/denominator : 0.0f;
    confidence = juce::jlimit(0.0f, 1.0f, 1.0f - best);
    return (float)sr / ((float)bestLag + juce::jlimit(-0.5f, 0.5f, offset));
}
int PitchEngine::nearestScaleNote(float midi, const AuraParams& p) const noexcept
{
    static constexpr int major[7] = {0,2,4,5,7,9,11};
    static constexpr int minor[7] = {0,2,3,5,7,8,10};
    const int* scale = p.minor ? minor : major;
    const int centre = (int)std::floor(midi);
    int best = (int)std::round(midi);
    float distance = 1000.0f;
    for (int note = centre - 2; note <= centre + 3; ++note)
    {
        const int pc = ((note - p.key) % 12 + 12) % 12;
        bool allowed = false;
        for (int i = 0; i < 7; ++i) allowed = allowed || (scale[i] == pc);
        const float d = std::abs(midi - (float)note);
        if (allowed && d < distance) { distance = d; best = note; }
    }
    return best;
}
void PitchEngine::updatePitch(const AuraParams& p) noexcept
{
    for (int i = 0; i < windowSize; ++i) monoFrame[(size_t)i] = ring[(size_t)((ringWrite + i) % windowSize)];
    float confidence = 0.0f;
    const float f0 = p.automatic ? detectYin(monoFrame.data(), windowSize, confidence) : 0.0f;
    confidenceValue = confidence;
    if (f0 > 0.0f && confidence > (0.18f + p.intelligence * 0.25f))
    {
        currentF0 = f0;
        const float midi = 69.0f + 12.0f * std::log2(f0 / 440.0f);
        detectedMidiValue = midi;
        const int candidate = nearestScaleNote(midi, p);
        if (targetMidi < 0.0f || std::abs(midi - targetMidi) > 0.72f) targetMidi = (float)candidate;
        const float error = targetMidi - midi;
        const float deadZone = 0.015f + (1.0f - p.naturalness) * 0.16f;
        const float precision = 0.65f + 0.35f * p.fine;
        float wanted = std::abs(error) <= deadZone ? 0.0f : error * p.correction * precision;
        wanted *= (1.0f - 0.45f * p.variation);
        const float tauMs = 4.0f + (1.0f - p.speed) * 115.0f * (0.45f + 0.55f*p.transition);
        const float alpha = 1.0f - std::exp(-(1000.0f * hopSize / (float)sr) / tauMs);
        correctionSemitones += alpha * (wanted - correctionSemitones);
        correctedMidiValue = midi + correctionSemitones;
    }
    else
    {
        detectedMidiValue = correctedMidiValue = 0.0f;
        targetMidi = -1.0f;
        const float alpha = 1.0f - std::exp(-(1000.0f * hopSize / (float)sr) / 45.0f);
        correctionSemitones += alpha * (0.0f - correctionSemitones);
        currentF0 = 0.0f;
    }
    stretcher.setTransposeSemitones(correctionSemitones);
    if (p.formantPreserve && currentF0 > 0.0f)
    {
        stretcher.setFormantBase(currentF0 / (float)sr);
        stretcher.setFormantSemitones(-correctionSemitones, true);
    }
}
void PitchEngine::process(juce::AudioBuffer<float>& buffer, const AuraParams& p)
{
    const int channels = buffer.getNumChannels(), total = buffer.getNumSamples();
    if (channels < 1 || total < 1) return;
    int offset = 0;
    while (offset < total)
    {
        const int count = juce::jmin(juce::jmin(hopSize, maxBlockSize), total - offset);
        for (int i = 0; i < count; ++i)
        {
            const float l = buffer.getReadPointer(0)[offset + i];
            const float r = channels > 1 ? buffer.getReadPointer(1)[offset + i] : l;
            ring[(size_t)ringWrite] = 0.5f * (l + r);
            ringWrite = (ringWrite + 1) % windowSize;
            if (++samplesSinceAnalysis >= hopSize) { samplesSinceAnalysis = 0; updatePitch(p); }
            inputScratch.setSample(0, i, l); inputScratch.setSample(1, i, r);
        }
        float* inPtrs[2] = { inputScratch.getWritePointer(0), inputScratch.getWritePointer(1) };
        float* outPtrs[2] = { outputScratch.getWritePointer(0), outputScratch.getWritePointer(1) };
        stretcher.process(inPtrs, count, outPtrs, count);
        for (int i = 0; i < count; ++i)
        {
            buffer.getWritePointer(0)[offset + i] = outputScratch.getReadPointer(0)[i];
            if (channels > 1) buffer.getWritePointer(1)[offset + i] = outputScratch.getReadPointer(1)[i];
        }
        offset += count;
    }
}
