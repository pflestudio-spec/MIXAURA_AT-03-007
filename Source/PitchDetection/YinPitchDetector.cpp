#include "YinPitchDetector.h"
#include <cmath>
#include <algorithm>

namespace aura
{
void YinPitchDetector::prepare (double sampleRate, float minHz, float maxHz)
{
    sr = sampleRate;
    decim = std::max (1, (int) std::lround (sr / 22050.0));
    decSr = sr / decim;

    aa1.setLowpass (sr, decSr * 0.42);
    aa2.setLowpass (sr, decSr * 0.42);

    minLag = std::max (2, (int) std::floor (decSr / maxHz));
    maxLag = (int) std::ceil (decSr / minHz);
    // YIN needs enough waveform context to distinguish the fundamental from strong
    // harmonics. A one-period window is fragile on low male voices; use at least two
    // periods of the lowest allowed note. The detector runs inside the PSOLA lookahead,
    // so this longer analysis context does not add host-reported latency.
    windowSize = std::max (2 * maxLag, (int) (decSr * 0.012));
    frameLen = windowSize + maxLag + 2;
    hopSize = std::max (32, (int) (decSr * 0.005));
    searchMin = minLag;
    searchMax = maxLag;

    history.assign ((size_t) frameLen, 0.0f);
    frame.assign ((size_t) frameLen, 0.0f);
    diff.assign ((size_t) maxLag + 2, 1.0f);
    reset();
}

void YinPitchDetector::setSearchRange (float minHz, float maxHz) noexcept
{
    searchMin = std::clamp ((int) std::floor (decSr / std::max (maxHz, 1.0f)), minLag, maxLag - 2);
    searchMax = std::clamp ((int) std::ceil (decSr / std::max (minHz, 1.0f)), searchMin + 2, maxLag);
}

void YinPitchDetector::reset()
{
    std::fill (history.begin(), history.end(), 0.0f);
    aa1.reset(); aa2.reset();
    histPos = decimCounter = hopCounter = 0;
    frequency = confidence = 0.0f;
    energetic = false;
}

bool YinPitchDetector::pushSample (float x) noexcept
{
    const float y = aa2.process (aa1.process (x));
    if (++decimCounter < decim) return false;
    decimCounter = 0;

    history[(size_t) histPos] = y;
    histPos = (histPos + 1) % frameLen;

    if (++hopCounter >= hopSize)
    {
        hopCounter = 0;
        analyse();
        return true;
    }
    return false;
}

void YinPitchDetector::analyse() noexcept
{
    for (int i = 0; i < frameLen; ++i)
        frame[(size_t) i] = history[(size_t) ((histPos + i) % frameLen)];

    // Use two periods of the last trusted estimate when possible. A fixed window
    // based on the bottom of the singer's entire range makes every higher note wait
    // unnecessarily long before a new target can be recognized.
    const int estimatedLag = frequency > 0.0f
        ? std::clamp ((int) std::lround (decSr / frequency), searchMin, searchMax)
        : searchMax;
    const int win = std::clamp (std::max (2 * estimatedLag, (int) (decSr * 0.010)), 32, windowSize);
    const int top = std::min (searchMax + 1, maxLag);
    // The ring is copied oldest-to-newest. Anchor the analysis at its newest samples;
    // using frame[0] silently analysed an older section of the buffer, adding avoidable
    // note-tracking lag (especially after enlarging the YIN window).
    const int frameStart = std::max (0, frameLen - (win + top + 1));
    const float* f = frame.data() + frameStart;

    double energy = 0.0;
    for (int j = 0; j < win; ++j) energy += (double) f[j] * f[j];
    energetic = std::sqrt (energy / win) >= silenceRms;
    if (! energetic)
    {
        frequency = confidence = 0.0f;
        return;
    }

    // Difference function + cumulative mean normalisation (only up to the search range)
    diff[0] = 1.0f;
    double running = 0.0;
    for (int tau = 1; tau <= top; ++tau)
    {
        double s = 0.0;
        for (int j = 0; j < win; ++j)
        {
            const float d = f[j] - f[j + tau];
            s += (double) d * d;
        }
        running += s;
        diff[(size_t) tau] = running > 0.0 ? (float) (s * tau / running) : 1.0f;
    }

    int best = -1;
    for (int tau = searchMin; tau <= searchMax; ++tau)
    {
        if (diff[(size_t) tau] < threshold)
        {
            while (tau + 1 <= searchMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    }

    if (best < 0) // fallback: global minimum, if still clearly periodic
    {
        int gm = searchMin;
        for (int tau = searchMin + 1; tau <= searchMax; ++tau)
            if (diff[(size_t) tau] < diff[(size_t) gm]) gm = tau;
        if (diff[(size_t) gm] < fallbackThreshold) best = gm;
    }

    // Harmonic guard: when the second/third harmonic dominates the fundamental,
    // YIN can find a convincing dip at T/2 or T/3 before the true period T.
    // A true fundamental normally has a very low CMNDF value; only reconsider
    // a relatively weak first dip, then test integer-period multiples for a much
    // stronger minimum. This avoids turning a clean fundamental into a sub-octave.
    if (best > 0 && diff[(size_t) best] > 0.03f)
    {
        int fundamentalLag = best;
        float fundamentalScore = diff[(size_t) best];
        for (int harmonic = 2; harmonic <= 4; ++harmonic)
        {
            const int centre = best * harmonic;
            if (centre > searchMax) break;
            const int lo = std::max (searchMin, centre - 2);
            const int hi = std::min (searchMax, centre + 2);
            int candidate = lo;
            for (int tau = lo + 1; tau <= hi; ++tau)
                if (diff[(size_t) tau] < diff[(size_t) candidate]) candidate = tau;

            const float candidateScore = diff[(size_t) candidate];
            if (candidateScore < fundamentalScore * 0.65f
                && candidateScore < 0.08f)
            {
                // Choose the shortest multiple with a clearly stronger minimum.
                // Longer multiples are also periodic and can be even lower, but
                // would incorrectly report an octave (or more) below the true F0.
                fundamentalLag = candidate;
                fundamentalScore = candidateScore;
                break;
            }
        }
        best = fundamentalLag;
    }

    if (best < 0)
    {
        frequency = confidence = 0.0f;
        return;
    }

    double shift = 0.0;
    if (best > 1 && best < top)
    {
        const double a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const double den = a + c - 2.0 * b;
        if (std::abs (den) > 1e-12) shift = std::clamp (0.5 * (a - c) / den, -1.0, 1.0);
    }

    frequency = (float) (decSr / (best + shift));
    confidence = std::clamp (1.0f - diff[(size_t) best], 0.0f, 1.0f);
}
} // namespace aura
