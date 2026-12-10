#include "PitchCorrector.h"
#include <cmath>
#include <algorithm>

namespace aura
{
namespace
{
float coeffFor (double ms, double rate) { return ms < 0.5 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * rate))); }
constexpr int voicedLossHops = 3;  // ~15 ms before the display says "unvoiced"
constexpr int holdHops = 16;       // ~80 ms of held correction across gaps
}

void PitchCorrector::prepare (double sampleRate)
{
    sr = sampleRate;
    releaseCoeff = coeffFor (40.0, sr);
    setParameters (params);
    reset();
}

void PitchCorrector::reset()
{
    voiced = false;
    gate = 1.0f;
    settleHops = fastHops = 0; noteOffset = 0.0f; transitionRemaining = 0.0f;
    detectedMidi = centreMidi = targetPitch = desired = current = sustain = 0.0f;
    histCount = 0;
    target = candidate = -1;
    candidateHops = 0;
    unvoicedHops = 0;
}

void PitchCorrector::setParameters (const CorrectorParams& p) noexcept
{
    params = p;
    params.amount = std::clamp (p.amount, 0.0f, 1.0f);
    params.humanize = std::clamp (p.humanize, 0.0f, 1.0f);
    params.vibrato = std::clamp (p.vibrato, 0.0f, 2.0f);
    params.toleranceCents = std::clamp (p.toleranceCents, 0.0f, 100.0f);
    params.toleranceMs = std::clamp (p.toleranceMs, 0.0f, 1000.0f);
    params.flex = std::clamp (p.flex, 0.0f, 1.0f);
    params.a4 = std::clamp (p.a4, 400.0f, 480.0f);
    speedCoeff = coeffFor (p.speedMs, sr);
}

float PitchCorrector::median3 (float m) noexcept
{
    hist[0] = hist[1]; hist[1] = hist[2]; hist[2] = m;
    if (histCount < 3) { ++histCount; return m; }
    const float a = hist[0], b = hist[1], c = hist[2];
    return std::max (std::min (a, b), std::min (std::max (a, b), c));
}

void PitchCorrector::onPitchEstimate (float hz, float confidence, double hopSeconds) noexcept
{
    // A weak YIN fallback can lock to a harmonic or noisy consonant. Treat uncertain
    // frames as unvoiced so the existing short-gap hold preserves the last valid note
    // instead of steering the shifter toward a false target.
    constexpr float minimumConfidence = 0.62f;
    if (! std::isfinite (hz) || ! std::isfinite (confidence) || confidence < minimumConfidence)
        hz = 0.0f;

    if (hz <= 0.0f)
    {
        ++unvoicedHops;
        if (unvoicedHops > voicedLossHops) voiced = false;
        if (unvoicedHops > holdHops) { desired = 0.0f; target = -1; histCount = 0; sustain = 0.0f; }
        coeff = releaseCoeff; // never snap
        return;
    }

    const bool resumed = unvoicedHops > holdHops || target < 0;
    const bool afterGap = unvoicedHops > voicedLossHops; // new onset: no legato to glide from
    unvoicedHops = 0;

    const float raw = 69.0f + 12.0f * std::log2 (hz / params.a4);
    const float midi = median3 (raw);
    if (resumed) centreMidi = midi;
    voiced = true;

    // Note centre (vibrato removed). Re-locks at once on a big jump, or when the voice has clearly settled
    // on a new pitch for 15 ms (end of a portamento) -> vibrato is never confused with a note change.
    // After a re-lock the centre follows quickly for 60 ms. In steady singing use a 35 ms
    // time constant: 100 ms made short legato syllables lag behind the singer, leaving the
    // previous scale target active for much of a 100-150 ms note. 35 ms still averages
    // 5-6 Hz vibrato, while allowing a genuine new note to settle before its correction window.
    // A 25 ms steady centre tracker follows short sung notes more closely while still averaging 5-6 Hz vibrato.
    const float a = (float) (1.0 - std::exp (-hopSeconds / (fastHops > 0 ? 0.015 : 0.025)));
    if (fastHops > 0) --fastHops;
    centreMidi += (midi - centreMidi) * a;
    const float off = std::abs (midi - centreMidi);
    settleHops = off > 0.8f ? settleHops + 1 : 0;
    if (off > 1.5f || settleHops >= 3 || afterGap) { centreMidi = midi; settleHops = 0; fastHops = 12; }

    // Target with hysteresis: stay on the current note until clearly closer to another
    const bool keep = target >= 0 && quantizer.isAllowed (target) && std::abs (centreMidi - (float) target) < 0.62f;
    const int prev = target;
    const int proposed = keep ? target : quantizer.nearest (centreMidi);

    // Debounce ordinary semitone changes across consecutive detector hops. This rejects
    // brief pitch-detector excursions at consonants/vibrato boundaries without delaying
    // clear leaps or a fresh phrase onset. The subsequent Note Transition still glides
    // the correction offset, preserving the singer's portamento.
    if (proposed == target)
    {
        candidate = target;
        candidateHops = 0;
    }
    else if (target < 0 || afterGap || std::abs (proposed - target) >= 4)
    {
        target = proposed;
        candidate = target;
        candidateHops = 0;
    }
    else
    {
        if (candidate != proposed) { candidate = proposed; candidateHops = 1; }
        else ++candidateHops;
        if (candidateHops >= 2)
        {
            target = candidate;
            candidateHops = 0;
        }
    }

    if (target < 0) { desired = 0.0f; coeff = releaseCoeff; detectedMidi = midi; return; }

    if (target != prev) sustain = 0.0f; else sustain += (float) hopSeconds;

    // Note Transition: the correction OFFSET (target - sung centre) glides between notes. The singer's own
    // movement is never pulled back toward the previous note.
    const float offsetTarget = (float) target - centreMidi;
    const bool immediate = resumed || afterGap || prev < 0 || (target != prev && params.transitionMs < 0.5f);
    if (immediate)
    {
        noteOffset = offsetTarget;
        transitionRemaining = 0.0f;
        gate = params.toleranceMs > 0.0f ? 0.0f : 1.0f;
    }
    else if (target != prev)
        transitionRemaining = params.transitionMs * 0.001f;

    // Use Note Transition only for the actual move to a new note. Once that glide
    // has elapsed, follow the vibrato-free centre separately: a quicker follow when
    // vibrato is disabled removes more of the singer's modulation; the natural mode
    // keeps a slower centre follow so the original vibrato remains intact.
    const float followMs = (params.vibratoOn && params.vibrato > 0.05f) ? 35.0f : 15.0f;
    const float offsetMs = transitionRemaining > 0.0f ? params.transitionMs : followMs;
    const float offsetCoeff = offsetMs < 0.5f ? 1.0f
        : (float) (1.0 - std::exp (-hopSeconds / (offsetMs * 0.001f)));
    noteOffset += (offsetTarget - noteOffset) * offsetCoeff;
    transitionRemaining = std::max (0.0f, transitionRemaining - (float) hopSeconds);

    // Correction = offset to the target; the natural deviation (vibrato) is removed, kept (depth 100 %) or scaled.
    const float dev = midi - centreMidi;
    // PSOLA slightly attenuates fast pitch modulation during resynthesis. Keep 100%\n    // unity (the original vibrato depth), and apply a small calibrated compensation\n    // only when the user asks to enhance vibrato above 100%.\n    const float vibKeep = params.vibratoOn\n        ? (params.vibrato <= 1.0f ? params.vibrato : 1.0f + (params.vibrato - 1.0f) * 1.05f)\n        : 0.0f;
    float note = noteOffset;
    if (std::abs (offsetTarget) * 100.0f <= params.toleranceCents) note = 0.0f; // Tolerance Cents
    float d = note - (1.0f - vibKeep) * dev;

    // Tolerance Time: short notes / passing tones are left untouched; correction fades in after the hold time
    const float gTarget = sustain * 1000.0f >= params.toleranceMs ? 1.0f : 0.0f;
    gate += (gTarget - gate) * (float) std::min (1.0, hopSeconds / 0.02);
    d *= gate;
    if (! params.enabled) d = 0.0f;

    const float distCents = std::abs ((float) target - centreMidi) * 100.0f;
    d *= 1.0f - params.flex * std::min (1.0f, distCents / 50.0f); // Flex-Tune
    d *= params.amount;                                            // Correction Amount
    desired = std::clamp (d, -12.0f, 12.0f);

    // Humanize: sustained notes are corrected progressively slower (up to 4x)
    const float slow = 1.0f + 3.0f * params.humanize * std::min (1.0f, sustain / 0.35f);
    // On a confirmed new note/phrase onset, use a short attack window so fast
    // 100-120 ms syllables are already corrected before their centre has passed.
    // Steady notes retain the user's Speed and Humanize settings unchanged.
    const float responseMs = fastHops > 0 ? std::min (params.speedMs, 6.0f)
                                          : params.speedMs * slow;
    coeff = coeffFor (responseMs, sr);
    if (params.speedMs < 0.5f && params.humanize <= 0.0f) coeff = 1.0f;
    detectedMidi = midi;
}

float PitchCorrector::nextRatio() noexcept
{
    current += (desired - current) * coeff;
    return std::exp2 (current / 12.0f);
}
} // namespace aura
