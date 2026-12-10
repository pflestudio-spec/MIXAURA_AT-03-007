#include "PitchEngine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr double inputHz = 237.0;
constexpr double targetHz = 246.9416506; // B3, nearest allowed note in C major

std::vector<float> makeVocal(double sr, double seconds)
{
    std::vector<float> audio((size_t) std::llround(sr * seconds));
    double phase = 0.0;
    for (size_t i = 0; i < audio.size(); ++i)
    {
        const double t = (double) i / sr;
        const double vibratoCents = 6.0 * std::sin(2.0 * juce::MathConstants<double>::pi * 5.2 * t);
        const double f0 = inputHz * std::pow(2.0, vibratoCents / 1200.0);
        phase += 2.0 * juce::MathConstants<double>::pi * f0 / sr;

        double sample = 0.0;
        for (int harmonic = 1; harmonic <= 14; ++harmonic)
        {
            const double frequency = f0 * harmonic;
            const double formant1 = std::exp(-std::pow((frequency - 720.0) / 420.0, 2.0));
            const double formant2 = std::exp(-std::pow((frequency - 1250.0) / 560.0, 2.0));
            const double envelope = formant1 + 0.65 * formant2 + 0.12;
            sample += envelope * std::sin(phase * harmonic) / harmonic;
        }

        // A 60 ms consonant-like gap checks that short detector dropouts do not
        // release the pitch correction envelope or create a new-note snap.
        if (t >= 1.00 && t < 1.06)
            sample = 0.0;

        audio[i] = (float) (0.16 * sample);
    }
    return audio;
}

double estimateF0(const std::vector<float>& audio, double sr, size_t start, size_t length)
{
    if (start + length + (size_t) std::ceil(sr / 180.0) >= audio.size())
        return 0.0;

    const int minLag = (int) std::floor(sr / 280.0);
    const int maxLag = (int) std::ceil(sr / 205.0);
    auto correlation = [&](int lag)
    {
        double sum = 0.0, energyA = 0.0, energyB = 0.0;
        const size_t count = length - (size_t) lag;
        for (size_t i = 0; i < count; ++i)
        {
            const double a = audio[start + i];
            const double b = audio[start + i + (size_t) lag];
            sum += a * b;
            energyA += a * a;
            energyB += b * b;
        }
        return sum / std::sqrt(std::max(energyA * energyB, 1.0e-18));
    };

    int bestLag = minLag;
    double best = -2.0;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        const double value = correlation(lag);
        if (value > best) { best = value; bestLag = lag; }
    }

    const double y0 = correlation(std::max(minLag, bestLag - 1));
    const double y1 = correlation(bestLag);
    const double y2 = correlation(std::min(maxLag, bestLag + 1));
    const double denominator = y0 - 2.0 * y1 + y2;
    const double offset = std::abs(denominator) > 1.0e-12
        ? 0.5 * (y0 - y2) / denominator : 0.0;
    return sr / ((double) bestLag + std::clamp(offset, -0.5, 0.5));
}

struct Render
{
    std::vector<float> input, output;
    int latency = 0;
    bool finite = true;
    float peak = 0.0f;
};

Render render(double sr, int blockSize, bool bypass)
{
    PitchEngine engine;
    engine.prepare(sr, blockSize);

    AuraParams params;
    params.key = 0;                 // C major
    params.minor = false;
    params.intelligence = 0.85f;
    params.correction = 1.0f;
    params.naturalness = 0.95f;
    params.variation = 0.90f;
    params.transition = 0.80f;
    params.fine = 1.0f;
    params.speed = 0.90f;
    params.automatic = true;
    params.formantPreserve = true;

    Render result;
    result.input = makeVocal(sr, 2.5);
    result.output.resize(result.input.size());
    result.latency = engine.latencySamples();

    for (size_t offset = 0; offset < result.input.size(); offset += (size_t) blockSize)
    {
        const int count = (int) std::min((size_t) blockSize, result.input.size() - offset);
        juce::AudioBuffer<float> block(2, count);
        for (int i = 0; i < count; ++i)
        {
            const float sample = result.input[offset + (size_t) i];
            block.setSample(0, i, sample);
            block.setSample(1, i, sample);
        }

        engine.process(block, params, bypass);
        for (int i = 0; i < count; ++i)
        {
            const float sample = block.getSample(0, i);
            result.output[offset + (size_t) i] = sample;
            if (! std::isfinite(sample)) result.finite = false;
            result.peak = std::max(result.peak, std::abs(sample));
        }
    }
    return result;
}

double centsError(double measured, double expected)
{
    return measured > 0.0 ? 1200.0 * std::log2(measured / expected) : 9999.0;
}
}

int main()
{
    int failures = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        for (int block : { 32, 64, 128, 256, 512, 1024 })
        {
            const auto result = render(sr, block, false);
            const size_t start = (size_t) result.latency + (size_t) (sr * 1.65);
            const double measured = estimateF0(result.output, sr, start, (size_t) (sr * 0.08));
            const double error = centsError(measured, targetHz);
            const bool ok = result.finite && result.peak < 1.5f && std::abs(error) < 40.0;
            if (! ok) ++failures;
            std::printf("[%s] correction %.0f Hz block %d | output %.2f Hz | error %+.1f cents | latency %.1f ms | peak %.3f\n",
                        ok ? "PASS" : "FAIL", sr, block, measured, error,
                        1000.0 * result.latency / sr, result.peak);
        }
    }

    const auto bypass = render(48000.0, 128, true);
    const size_t bypassStart = (size_t) bypass.latency + (size_t) (48000.0 * 0.70);
    const double bypassHz = estimateF0(bypass.output, 48000.0, bypassStart, 3840);
    const double bypassError = centsError(bypassHz, inputHz);
    const bool bypassOk = bypass.finite && std::abs(bypassError) < 18.0;
    if (! bypassOk) ++failures;
    std::printf("[%s] latency-aligned bypass | output %.2f Hz | error %+.1f cents\n",
                bypassOk ? "PASS" : "FAIL", bypassHz, bypassError);

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
