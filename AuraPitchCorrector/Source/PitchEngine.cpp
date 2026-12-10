#include "PitchEngine.h"

void PitchEngine::prepare(double sampleRate, int maxBlock)
{
    sr = sampleRate;
    maxBlockSize = juce::jmax(64, maxBlock);

    // Keep pitch analysis near 22–24 kHz at every host sample rate. This avoids
    // the low-note blind spot and excessive O(N*lag) work at 88.2/96 kHz.
    analysisDecimation = juce::jmax(1, (int) std::lround(sr / 24000.0));
    analysisSr = sr / (double) analysisDecimation;
    windowSize = 2048;
    hopSize = 128;

    ring.assign((size_t) windowSize, 0.0f);
    monoFrame.assign((size_t) windowSize, 0.0f);
    const int maxLag = juce::jmax(2, (int) std::ceil(analysisSr / 45.0));
    difference.assign((size_t) maxLag + 2, 0.0f);
    cumulative.assign((size_t) maxLag + 2, 1.0f);

    inputScratch.setSize(2, maxBlockSize, false, true, true);
    outputScratch.setSize(2, maxBlockSize, false, true, true);

    // A gentle pre-filter prevents high-frequency content from folding into the
    // analysis band when the mono detector stream is decimated.
    analysisFilterCoeff = (float) (1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * 6500.0 / sr));

    stretcher.presetDefault(2, (float) sr, true);
    latency = stretcher.inputLatency() + stretcher.outputLatency();
    dryDelaySize = juce::jmax(1, latency + 1);
    dryDelayLeft.assign((size_t) dryDelaySize, 0.0f);
    dryDelayRight.assign((size_t) dryDelaySize, 0.0f);
    bypassCoeff = (float) (1.0 - std::exp(-1.0 / (0.020 * sr)));
    reset();
}

void PitchEngine::reset()
{
    std::fill(ring.begin(), ring.end(), 0.0f);
    std::fill(monoFrame.begin(), monoFrame.end(), 0.0f);
    std::fill(difference.begin(), difference.end(), 0.0f);
    std::fill(cumulative.begin(), cumulative.end(), 1.0f);
    std::fill(dryDelayLeft.begin(), dryDelayLeft.end(), 0.0f);
    std::fill(dryDelayRight.begin(), dryDelayRight.end(), 0.0f);
    ringWrite = decimationCounter = samplesSinceAnalysis = 0;
    dryWrite = 0;
    analysisFilterState = 0.0f;
    bypassMix = 0.0f;
    centreMidi = 0.0f;
    targetMidi = -1.0f;
    targetCandidate = -1;
    candidateFrames = unvoicedFrames = 0;
    correctionSemitones = 0.0f;
    detectedMidiValue = correctedMidiValue = confidenceValue = currentF0 = 0.0f;
    stretcher.reset();
}

float PitchEngine::detectYin(const float* x, int n, float& confidence) noexcept
{
    const int minLag = juce::jmax(2, (int) std::floor(analysisSr / 1100.0));
    const int maxLag = juce::jmin((int) difference.size() - 2, (int) std::ceil(analysisSr / 45.0));
    const int usable = n - maxLag - 1;
    confidence = 0.0f;
    if (usable < 512 || maxLag <= minLag) return 0.0f;

    double energy = 0.0;
    for (int i = 0; i < usable; ++i)
        energy += (double) x[i] * x[i];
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
        difference[(size_t) lag] = (float) sum;
    }

    double running = 0.0;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        running += difference[(size_t) lag];
        cumulative[(size_t) lag] = (float) (difference[(size_t) lag] * lag / juce::jmax(running, 1.0e-12));
    }

    int bestLag = -1;
    float best = 0.25f;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        const float value = cumulative[(size_t) lag];
        if (value < best)
        {
            best = value;
            bestLag = lag;
            if (value < 0.12f) break;
        }
    }
    if (bestLag < 0) return 0.0f;

    const float y0 = cumulative[(size_t) juce::jmax(minLag, bestLag - 1)];
    const float y1 = cumulative[(size_t) bestLag];
    const float y2 = cumulative[(size_t) juce::jmin(maxLag, bestLag + 1)];
    const float denominator = y0 - 2.0f * y1 + y2;
    const float offset = std::abs(denominator) > 1.0e-9f
        ? 0.5f * (y0 - y2) / denominator : 0.0f;
    confidence = juce::jlimit(0.0f, 1.0f, 1.0f - best);
    return (float) analysisSr / ((float) bestLag + juce::jlimit(-0.5f, 0.5f, offset));
}

int PitchEngine::nearestScaleNote(float midi, const AuraParams& p) const noexcept
{
    static constexpr int major[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    const int* scale = p.minor ? minor : major;
    const int centre = (int) std::floor(midi);
    int best = (int) std::round(midi);
    float distance = 1000.0f;
    for (int note = centre - 2; note <= centre + 3; ++note)
    {
        const int pc = ((note - p.key) % 12 + 12) % 12;
        bool allowed = false;
        for (int i = 0; i < 7; ++i)
            allowed = allowed || (scale[i] == pc);
        const float d = std::abs(midi - (float) note);
        if (allowed && d < distance)
        {
            distance = d;
            best = note;
        }
    }
    return best;
}

void PitchEngine::updatePitch(const AuraParams& p) noexcept
{
    for (int i = 0; i < windowSize; ++i)
        monoFrame[(size_t) i] = ring[(size_t) ((ringWrite + i) % windowSize)];

    float confidence = 0.0f;
    const float f0 = p.automatic ? detectYin(monoFrame.data(), windowSize, confidence) : 0.0f;
    confidenceValue = confidence;
    const float confidenceGate = 0.18f + p.intelligence * 0.25f;

    if (f0 > 0.0f && confidence >= confidenceGate)
    {
        unvoicedFrames = 0;
        currentF0 = f0;
        const float midi = 69.0f + 12.0f * std::log2(f0 / 440.0f);
        detectedMidiValue = midi;

        const int candidate = nearestScaleNote(midi, p);
        if (targetMidi < 0.0f)
        {
            targetMidi = (float) candidate;
            centreMidi = midi;
            targetCandidate = -1;
            candidateFrames = 0;
        }
        else if (candidate != (int) std::lround(targetMidi) && std::abs(midi - targetMidi) > 0.48f)
        {
            if (candidate != targetCandidate)
            {
                targetCandidate = candidate;
                candidateFrames = 1;
            }
            else
                ++candidateFrames;

            // Adjacent-note changes need ~16 ms of evidence; large leaps are accepted faster.
            const int requiredFrames = std::abs(candidate - (int) std::lround(targetMidi)) >= 4 ? 2 : 3;
            if (candidateFrames >= requiredFrames)
            {
                targetMidi = (float) candidate;
                centreMidi = midi;
                targetCandidate = -1;
                candidateFrames = 0;
            }
            else
            {
                const float centreAlpha = (float) (1.0 - std::exp(-((double) hopSize / analysisSr) / 0.080));
                centreMidi += (midi - centreMidi) * centreAlpha;
            }
        }
        else
        {
            targetCandidate = -1;
            candidateFrames = 0;
            const float centreAlpha = (float) (1.0 - std::exp(-((double) hopSize / analysisSr) / 0.080));
            centreMidi += (midi - centreMidi) * centreAlpha;
        }

        const float noteError = targetMidi - centreMidi;
        const float deadZone = 0.015f + (1.0f - p.naturalness) * 0.16f;
        const float precision = 0.65f + 0.35f * p.fine;
        float wanted = 0.0f;
        if (std::abs(noteError) > deadZone)
        {
            const float vibrato = midi - centreMidi;
            // Variation preserves the singer's vibrato instead of weakening the
            // entire note correction and leaving the vocal flat between notes.
            wanted = (noteError - vibrato * (1.0f - p.variation)) * p.correction * precision;
        }

        const float tauMs = 6.0f + (1.0f - p.speed) * 110.0f * (0.45f + 0.55f * p.transition);
        const float hopMs = (float) (1000.0 * (double) hopSize / analysisSr);
        const float alpha = 1.0f - std::exp(-hopMs / tauMs);
        correctionSemitones += alpha * (wanted - correctionSemitones);
        correctedMidiValue = midi + correctionSemitones;
    }
    else
    {
        ++unvoicedFrames;
        if (targetMidi >= 0.0f && unvoicedFrames <= 12)
        {
            // Bridge short consonants and brief detector dropouts without releasing
            // the correction envelope or making the graph jump to zero.
            detectedMidiValue = centreMidi;
            correctedMidiValue = centreMidi + correctionSemitones;
        }
        else
        {
            detectedMidiValue = correctedMidiValue = 0.0f;
            targetMidi = -1.0f;
            targetCandidate = -1;
            candidateFrames = 0;
            centreMidi = 0.0f;
            currentF0 = 0.0f;
            const float hopMs = (float) (1000.0 * (double) hopSize / analysisSr);
            const float alpha = 1.0f - std::exp(-hopMs / 45.0f);
            correctionSemitones += alpha * (0.0f - correctionSemitones);
        }
    }

    stretcher.setTransposeSemitones(correctionSemitones);
    if (p.formantPreserve && currentF0 > 0.0f)
    {
        stretcher.setFormantBase(currentF0 / (float) sr);
        stretcher.setFormantSemitones(-correctionSemitones, true);
    }
    else
        stretcher.setFormantSemitones(0.0f);
}

void PitchEngine::process(juce::AudioBuffer<float>& buffer, const AuraParams& p, bool bypass)
{
    const int channels = buffer.getNumChannels();
    const int total = buffer.getNumSamples();
    if (channels < 1 || total < 1) return;

    int offset = 0;
    while (offset < total)
    {
        const int count = juce::jmin(juce::jmin(hopSize, maxBlockSize), total - offset);
        const std::int64_t chunkStart = dryWrite;

        for (int i = 0; i < count; ++i)
        {
            const float l = buffer.getReadPointer(0)[offset + i];
            const float r = channels > 1 ? buffer.getReadPointer(1)[offset + i] : l;
            const size_t dryIndex = (size_t) (dryWrite % dryDelaySize);
            dryDelayLeft[dryIndex] = l;
            dryDelayRight[dryIndex] = r;

            const float mono = 0.5f * (l + r);
            analysisFilterState += analysisFilterCoeff * (mono - analysisFilterState);
            if (++decimationCounter >= analysisDecimation)
            {
                decimationCounter = 0;
                ring[(size_t) ringWrite] = analysisFilterState;
                ringWrite = (ringWrite + 1) % windowSize;
                if (++samplesSinceAnalysis >= hopSize)
                {
                    samplesSinceAnalysis = 0;
                    updatePitch(p);
                }
            }

            inputScratch.setSample(0, i, l);
            inputScratch.setSample(1, i, r);
            ++dryWrite;
        }

        float* inPtrs[2] = { inputScratch.getWritePointer(0), inputScratch.getWritePointer(1) };
        float* outPtrs[2] = { outputScratch.getWritePointer(0), outputScratch.getWritePointer(1) };
        stretcher.process(inPtrs, count, outPtrs, count);

        const float bypassTarget = bypass ? 1.0f : 0.0f;
        for (int i = 0; i < count; ++i)
        {
            const std::int64_t sampleIndex = chunkStart + i;
            const std::int64_t readPosition = sampleIndex - latency;
            float dryL = 0.0f, dryR = 0.0f;
            if (readPosition >= 0)
            {
                const size_t readIndex = (size_t) (readPosition % dryDelaySize);
                dryL = dryDelayLeft[readIndex];
                dryR = dryDelayRight[readIndex];
            }

            bypassMix += (bypassTarget - bypassMix) * bypassCoeff;
            const float wetL = outputScratch.getReadPointer(0)[i];
            const float wetR = outputScratch.getReadPointer(1)[i];
            buffer.getWritePointer(0)[offset + i] = wetL + (dryL - wetL) * bypassMix;
            if (channels > 1)
                buffer.getWritePointer(1)[offset + i] = wetR + (dryR - wetR) * bypassMix;
        }
        offset += count;
    }
}
