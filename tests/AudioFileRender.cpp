#include "../Source/DSP/TuneEngine.h"
#include "../Source/PitchDetection/YinPitchDetector.h"
#include "../Source/VocalPresets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
struct WavData
{
    int sampleRate = 0;
    int channels = 0;
    std::vector<std::vector<float>> samples;
};

uint16_t readU16 (const std::vector<uint8_t>& bytes, size_t offset)
{
    return static_cast<uint16_t> (bytes[offset])
         | static_cast<uint16_t> (static_cast<uint16_t> (bytes[offset + 1]) << 8);
}

uint32_t readU32 (const std::vector<uint8_t>& bytes, size_t offset)
{
    return static_cast<uint32_t> (bytes[offset])
         | (static_cast<uint32_t> (bytes[offset + 1]) << 8)
         | (static_cast<uint32_t> (bytes[offset + 2]) << 16)
         | (static_cast<uint32_t> (bytes[offset + 3]) << 24);
}

void writeU16 (std::ostream& out, uint16_t value)
{
    const std::array<char, 2> bytes {
        static_cast<char> (value & 0xffu),
        static_cast<char> ((value >> 8) & 0xffu)
    };
    out.write (bytes.data(), static_cast<std::streamsize> (bytes.size()));
}

void writeU32 (std::ostream& out, uint32_t value)
{
    const std::array<char, 4> bytes {
        static_cast<char> (value & 0xffu),
        static_cast<char> ((value >> 8) & 0xffu),
        static_cast<char> ((value >> 16) & 0xffu),
        static_cast<char> ((value >> 24) & 0xffu)
    };
    out.write (bytes.data(), static_cast<std::streamsize> (bytes.size()));
}

WavData readPcm16Wav (const std::filesystem::path& path)
{
    std::ifstream input (path, std::ios::binary);
    if (! input)
        throw std::runtime_error ("Cannot open input WAV: " + path.string());

    const std::vector<uint8_t> bytes ((std::istreambuf_iterator<char> (input)), {});
    if (bytes.size() < 12 || std::string (bytes.begin(), bytes.begin() + 4) != "RIFF"
        || std::string (bytes.begin() + 8, bytes.begin() + 12) != "WAVE")
        throw std::runtime_error ("Input is not a RIFF/WAVE file.");

    int format = 0, channels = 0, sampleRate = 0, bitsPerSample = 0;
    size_t dataOffset = 0, dataSize = 0;
    for (size_t pos = 12; pos + 8 <= bytes.size();)
    {
        const std::string id (bytes.begin() + static_cast<std::ptrdiff_t> (pos),
                              bytes.begin() + static_cast<std::ptrdiff_t> (pos + 4));
        const auto size = static_cast<size_t> (readU32 (bytes, pos + 4));
        const size_t content = pos + 8;
        if (size > bytes.size() - content)
            throw std::runtime_error ("Truncated WAV chunk.");

        if (id == "fmt ")
        {
            if (size < 16)
                throw std::runtime_error ("WAV format chunk is too short.");
            format = readU16 (bytes, content);
            channels = readU16 (bytes, content + 2);
            sampleRate = static_cast<int> (readU32 (bytes, content + 4));
            bitsPerSample = readU16 (bytes, content + 14);
        }
        else if (id == "data")
        {
            dataOffset = content;
            dataSize = size;
        }

        const size_t paddedSize = size + (size & 1u);
        if (paddedSize > bytes.size() - content)
            break;
        pos = content + paddedSize;
    }

    if (format != 1 || bitsPerSample != 16 || channels < 1 || channels > 2
        || sampleRate < 8000 || dataSize == 0 || dataOffset == 0
        || dataSize % (static_cast<size_t> (channels) * 2) != 0)
        throw std::runtime_error ("Only mono/stereo 16-bit PCM WAV at >=8 kHz is supported.");

    const size_t frameCount = dataSize / (static_cast<size_t> (channels) * 2);
    WavData wav { sampleRate, channels, std::vector<std::vector<float>> (static_cast<size_t> (channels)) };
    for (auto& channel : wav.samples)
        channel.resize (frameCount);

    size_t offset = dataOffset;
    for (size_t frame = 0; frame < frameCount; ++frame)
        for (int channel = 0; channel < channels; ++channel)
        {
            const uint16_t raw = readU16 (bytes, offset);
            const int sample = raw < 0x8000u ? static_cast<int> (raw) : static_cast<int> (raw) - 0x10000;
            wav.samples[static_cast<size_t> (channel)][frame] = static_cast<float> (sample / 32768.0);
            offset += 2;
        }
    return wav;
}

void writePcm16Wav (const std::filesystem::path& path, const WavData& format,
                    const std::vector<std::vector<float>>& samples)
{
    if (samples.size() != static_cast<size_t> (format.channels))
        throw std::runtime_error ("Output channel count does not match the input.");
    const size_t frameCount = samples.front().size();
    for (const auto& channel : samples)
        if (channel.size() != frameCount)
            throw std::runtime_error ("Output channels have different lengths.");

    const uint64_t dataBytes64 = static_cast<uint64_t> (frameCount)
                               * static_cast<uint64_t> (format.channels) * 2u;
    if (dataBytes64 > 0xffffffffu - 36u)
        throw std::runtime_error ("Output exceeds the RIFF/WAVE size limit.");

    std::ofstream output (path, std::ios::binary);
    if (! output)
        throw std::runtime_error ("Cannot create output WAV: " + path.string());

    const auto dataBytes = static_cast<uint32_t> (dataBytes64);
    output.write ("RIFF", 4);
    writeU32 (output, 36u + dataBytes);
    output.write ("WAVEfmt ", 8);
    writeU32 (output, 16u);
    writeU16 (output, 1u);
    writeU16 (output, static_cast<uint16_t> (format.channels));
    writeU32 (output, static_cast<uint32_t> (format.sampleRate));
    writeU32 (output, static_cast<uint32_t> (format.sampleRate * format.channels * 2));
    writeU16 (output, static_cast<uint16_t> (format.channels * 2));
    writeU16 (output, 16u);
    output.write ("data", 4);
    writeU32 (output, dataBytes);

    for (size_t frame = 0; frame < frameCount; ++frame)
        for (int channel = 0; channel < format.channels; ++channel)
        {
            const float sample = samples[static_cast<size_t> (channel)][frame];
            if (! std::isfinite (sample))
                throw std::runtime_error ("DSP output contains NaN or infinity.");
            const float value = std::clamp (sample, -1.0f, 1.0f);
            const auto pcm = static_cast<int16_t> (std::lround (value * 32767.0f));
            writeU16 (output, static_cast<uint16_t> (pcm));
        }
    if (! output)
        throw std::runtime_error ("Failed while writing output WAV: " + path.string());
}

struct AudioMetrics
{
    double rms = 0.0;
    double peak = 0.0;
    double maximumStep = 0.0;
    double medianF0 = 0.0;
    double p10F0 = 0.0;
    double p90F0 = 0.0;
    size_t clippedSamples = 0;
    size_t voicedFrames = 0;
};

AudioMetrics measure (const WavData& format, const std::vector<std::vector<float>>& samples,
                      bool analysePitch = true)
{
    AudioMetrics result;
    double squareSum = 0.0;
    size_t sampleCount = 0;
    for (const auto& channel : samples)
        for (size_t i = 0; i < channel.size(); ++i)
        {
            const double value = channel[i];
            if (! std::isfinite (value))
                throw std::runtime_error ("Audio contains NaN or infinity.");
            squareSum += value * value;
            result.peak = std::max (result.peak, std::abs (value));
            ++sampleCount;
            if (std::abs (value) >= 0.999f)
                ++result.clippedSamples;
            if (i > 0)
                result.maximumStep = std::max (result.maximumStep,
                                               std::abs (value - channel[i - 1]));
        }
    if (sampleCount > 0)
        result.rms = std::sqrt (squareSum / static_cast<double> (sampleCount));

    if (! analysePitch)
        return result;

    aura::YinPitchDetector detector;
    detector.prepare (format.sampleRate, 60.0f, 1100.0f);
    std::vector<float> candidates;
    for (size_t i = 0; i < samples.front().size(); ++i)
    {
        float mono = 0.0f;
        for (const auto& channel : samples)
            mono += channel[i] / static_cast<float> (format.channels);
        if (detector.pushSample (mono) && detector.hadEnergy()
            && detector.getConfidence() >= 0.8f && detector.getFrequency() > 0.0f)
            candidates.push_back (detector.getFrequency());
    }
    if (! candidates.empty())
    {
        std::sort (candidates.begin(), candidates.end());
        const auto at = [&candidates] (double percentile)
        {
            const auto index = static_cast<size_t> (std::round (percentile * (candidates.size() - 1)));
            return candidates[index];
        };
        result.medianF0 = at (0.5);
        result.p10F0 = at (0.1);
        result.p90F0 = at (0.9);
        result.voicedFrames = candidates.size();
    }
    return result;
}

std::vector<std::vector<float>> render (const WavData& input, const aura::TuneSettings& settings)
{
    aura::TuneEngine engine;
    engine.prepare (input.sampleRate, input.channels);
    engine.setSettings (settings);

    const int latency = engine.getLatencySamples();
    const size_t inputFrames = input.samples.front().size();
    std::vector<std::vector<float>> delayed (static_cast<size_t> (input.channels),
                                             std::vector<float> (inputFrames + static_cast<size_t> (latency)));
    std::array<std::array<float, 512>, aura::TuneEngine::maxChannels> block {};
    std::array<float*, aura::TuneEngine::maxChannels> pointers {};

    for (auto& channel : block)
        channel.fill (0.0f);
    for (int channel = 0; channel < input.channels; ++channel)
        pointers[static_cast<size_t> (channel)] = block[static_cast<size_t> (channel)].data();

    const size_t totalFrames = inputFrames + static_cast<size_t> (latency);
    for (size_t offset = 0; offset < totalFrames;)
    {
        const int count = static_cast<int> (std::min<size_t> (512, totalFrames - offset));
        for (int channel = 0; channel < input.channels; ++channel)
            for (int i = 0; i < count; ++i)
            {
                const size_t sourceIndex = offset + static_cast<size_t> (i);
                block[static_cast<size_t> (channel)][static_cast<size_t> (i)] =
                    sourceIndex < inputFrames ? input.samples[static_cast<size_t> (channel)][sourceIndex] : 0.0f;
            }

        engine.process (pointers.data(), input.channels, count);
        for (int channel = 0; channel < input.channels; ++channel)
            std::copy_n (block[static_cast<size_t> (channel)].data(), count,
                        delayed[static_cast<size_t> (channel)].data() + offset);
        offset += static_cast<size_t> (count);
    }

    std::vector<std::vector<float>> aligned (static_cast<size_t> (input.channels),
                                             std::vector<float> (inputFrames));
    for (int channel = 0; channel < input.channels; ++channel)
        std::copy_n (delayed[static_cast<size_t> (channel)].data() + latency, inputFrames,
                     aligned[static_cast<size_t> (channel)].data());
    return aligned;
}

double differenceRms (const WavData& input, const std::vector<std::vector<float>>& output)
{
    double sum = 0.0;
    size_t count = 0;
    for (size_t channel = 0; channel < input.samples.size(); ++channel)
        for (size_t i = 0; i < input.samples[channel].size(); ++i)
        {
            const double difference = input.samples[channel][i] - output[channel][i];
            sum += difference * difference;
            ++count;
        }
    return count == 0 ? 0.0 : std::sqrt (sum / static_cast<double> (count));
}

void renderPresetMetrics (const WavData& source, const std::filesystem::path& outputDir)
{
    const auto csvPath = outputDir / "preset_metrics.csv";
    std::ofstream csv (csvPath);
    if (! csv)
        throw std::runtime_error ("Cannot create preset metrics file: " + csvPath.string());
    csv << "preset,speed_ms,transition_ms,amount,humanize,vibrato_enabled,vibrato_depth,"
           "flex_tune,formant_shift_st,formant_mode,rms,peak,max_step,clipped_samples,"
           "voiced_f0_frames,f0_p10_hz,f0_median_hz,f0_p90_hz,difference_rms\n";

    for (const auto& preset : mixaura::vocalPresets)
    {
        aura::TuneSettings settings;
        settings.scale = aura::ScaleQuantizer::Chromatic;
        settings.retuneMs = preset.speedMs;
        settings.transitionMs = preset.transitionMs;
        settings.toleranceCents = preset.toleranceCents;
        settings.toleranceMs = preset.toleranceMs;
        settings.amount = preset.amount;
        settings.humanize = preset.humanize;
        settings.vibratoOn = preset.vibratoEnabled;
        settings.vibrato = preset.vibratoDepth;
        settings.flexTune = preset.flexTune;
        settings.mix = preset.mix;
        settings.formantSt = preset.formantShiftSemitones;
        settings.formantMode = preset.formantMode;

        const auto output = render (source, settings);
        const auto metrics = measure (source, output, false);
        const auto difference = differenceRms (source, output);
        if (difference <= 1.0e-7)
            throw std::runtime_error (std::string ("Preset produced no measurable output change: ") + preset.name);

        csv << std::quoted (preset.name) << ','
            << preset.speedMs << ',' << preset.transitionMs << ',' << preset.amount << ','
            << preset.humanize << ',' << (preset.vibratoEnabled ? 1 : 0) << ','
            << preset.vibratoDepth << ',' << preset.flexTune << ','
            << preset.formantShiftSemitones << ',' << preset.formantMode << ','
            << metrics.rms << ',' << metrics.peak << ',' << metrics.maximumStep << ','
            << metrics.clippedSamples << ",,,,," << difference << '\n';

        std::cout << "Preset " << preset.name << ": output_difference_rms=" << difference
                  << " peak=" << metrics.peak
                  << " max_step=" << metrics.maximumStep
                  << " clipped_samples=" << metrics.clippedSamples << '\n';
    }
}

void printMetrics (const char* label, const WavData& format,
                   const std::vector<std::vector<float>>& samples)
{
    const auto m = measure (format, samples);
    std::cout << label << ": rms=" << m.rms
              << " peak=" << m.peak
              << " max_step=" << m.maximumStep
              << " clipped_samples=" << m.clippedSamples
              << " voiced_f0_frames=" << m.voicedFrames
              << " f0_p10/median/p90_hz=" << m.p10F0 << '/' << m.medianF0 << '/' << m.p90F0 << '\n';
}
}

int main (int argc, char** argv)
{
    if (argc != 3)
    {
        std::cerr << "Usage: AutoTune007AudioFileRenderer <input-pcm16.wav> <output-directory>\n";
        return 2;
    }

    try
    {
        const std::filesystem::path inputPath (argv[1]);
        const std::filesystem::path outputDir (argv[2]);
        std::filesystem::create_directories (outputDir);
        const auto source = readPcm16Wav (inputPath);

        std::cout << "Input: " << inputPath.filename().string()
                  << " duration_s=" << source.samples.front().size() / static_cast<double> (source.sampleRate)
                  << " sample_rate=" << source.sampleRate
                  << " channels=" << source.channels
                  << " bits=16\n";
        printMetrics ("Original", source, source.samples);

        aura::TuneSettings natural;
        natural.scale = aura::ScaleQuantizer::Chromatic;
        natural.retuneMs = 60.0f;
        natural.transitionMs = 120.0f;
        natural.amount = 0.8f;
        natural.humanize = 0.5f;
        natural.vibratoOn = true;
        natural.vibrato = 1.0f;
        const auto naturalOutput = render (source, natural);
        writePcm16Wav (outputDir / "correction_natural_chromatic.wav", source, naturalOutput);
        printMetrics ("Natural chromatic correction", source, naturalOutput);

        aura::TuneSettings aggressive;
        aggressive.scale = aura::ScaleQuantizer::Chromatic;
        aggressive.retuneMs = 0.0f;
        aggressive.transitionMs = 0.0f;
        aggressive.amount = 1.0f;
        aggressive.humanize = 0.0f;
        aggressive.vibratoOn = false;
        aggressive.vibrato = 0.0f;
        const auto aggressiveOutput = render (source, aggressive);
        writePcm16Wav (outputDir / "correction_aggressive_chromatic.wav", source, aggressiveOutput);
        printMetrics ("Aggressive chromatic correction", source, aggressiveOutput);

        renderPresetMetrics (source, outputDir);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Audio render failed: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
