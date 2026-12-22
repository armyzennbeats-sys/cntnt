// CNTNT audio analysis: what the visuals react to.
// One Analyzer turns audio into Features 120 times a second. The same code runs live (DAW input)
// and offline over a clip for export, so a rendered video looks exactly like the preview.
#pragma once
#include <cmath>
#include <vector>
#include <array>
#include <complex>
#include <algorithm>
#include <numeric>

namespace cntnt
{
constexpr int kBands = 32;
constexpr double kFeatureRate = 120.0;   // features per second
constexpr double kPi = 3.14159265358979323846;

struct Features
{
    std::array<float, kBands> bands {};  // 0..1, log-spaced 30 Hz - 16 kHz, auto-levelled
    float level = 0;                     // overall loudness 0..1
    float kick = 0, bass = 0, snare = 0, hats = 0, vox = 0;   // 0..1 part activity (pulses / envelopes)
    float onset = 0;                     // overall attack strength 0..1
    float beat = 0;                      // 1 on each beat, decays
    float beatPhase = 0;                 // 0..1 within the beat
    float barPhase = 0;                  // 0..1 within the bar (4 beats)
    int beatIndex = 0;
    float bpm = 120;
    // dB readouts for the tags
    float kickDb = -60, bassDb = -60, snareDb = -60, hatsDb = -60, voxDb = -60;
};

inline Features lerp (const Features& a, const Features& b, float t)
{
    Features f = t < 0.5f ? a : b;   // integer / phase fields from the nearer frame
    auto L = [t] (float x, float y) { return x + (y - x) * t; };
    for (int i = 0; i < kBands; ++i) f.bands[(size_t) i] = L (a.bands[(size_t) i], b.bands[(size_t) i]);
    f.level = L (a.level, b.level); f.kick = L (a.kick, b.kick); f.bass = L (a.bass, b.bass);
    f.snare = L (a.snare, b.snare); f.hats = L (a.hats, b.hats); f.vox = L (a.vox, b.vox);
    f.onset = L (a.onset, b.onset); f.beat = L (a.beat, b.beat);
    return f;
}

// small radix-2 FFT (in place)
inline void fft (std::vector<std::complex<float>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const float ang = (float) (-2.0 * kPi / (double) len);
        const std::complex<float> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<float> w (1.0f, 0.0f);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

class Analyzer
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        hop = std::max (64, (int) std::lround (fs / kFeatureRate));
        N = fs > 60000 ? 4096 : 2048;
        ring.assign ((size_t) N, 0.0f); ringPos = 0; sinceHop = 0;
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * (float) std::cos (2.0 * kPi * i / (N - 1));
        buf.resize ((size_t) N);
        mag.assign ((size_t) N / 2, 0.0f); prevMag.assign ((size_t) N / 2, 0.0f);
        // band edges, log 30 Hz - 16 kHz
        for (int b = 0; b <= kBands; ++b)
        {
            const double f = 30.0 * std::pow (16000.0 / 30.0, (double) b / kBands);
            edge[(size_t) b] = std::clamp ((int) std::lround (f / fs * N), 1, N / 2 - 1);
        }
        for (int b = 0; b < kBands; ++b) if (edge[(size_t) b + 1] <= edge[(size_t) b]) edge[(size_t) b + 1] = edge[(size_t) b] + 1;
        reset();
    }
    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        std::fill (prevMag.begin(), prevMag.end(), 0.0f);
        bandMax.fill (1e-4f); smBands.fill (0);
        out = Features(); levelMax = 1e-4f; fluxAvg = { 1e-3f, 1e-3f, 1e-3f, 1e-3f }; fluxPeak.fill (1e-6f); sinceHit.fill (1000);
        frames = 0;
    }

    void setInputGainDb (float db) { inGain = std::pow (10.0f, db / 20.0f); }

    // push mono samples; calls onFeatures(features) every hop
    template <typename Fn>
    void push (const float* x, int n, Fn&& onFeatures)
    {
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) ringPos] = x[i] * inGain;
            if (++ringPos >= N) ringPos = 0;
            if (++sinceHop >= hop) { sinceHop = 0; analyse(); onFeatures (out); }
        }
    }

    // beat clock from outside (DAW transport): overrides the internal pulse
    void setBeatClock (bool on, double ppq, double bpm)
    {
        extClock = on; extPpq = ppq; extBpm = bpm;
    }
    const Features& current() const { return out; }

private:
    float bandEnergy (int f0Hz, int f1Hz) const
    {
        const int a = std::clamp ((int) (f0Hz / fs * N), 1, N / 2 - 1), b = std::clamp ((int) (f1Hz / fs * N), a + 1, N / 2);
        float s = 0; for (int i = a; i < b; ++i) s += mag[(size_t) i] * mag[(size_t) i];
        return s;
    }
    float bandFlux (int f0Hz, int f1Hz) const
    {
        const int a = std::clamp ((int) (f0Hz / fs * N), 1, N / 2 - 1), b = std::clamp ((int) (f1Hz / fs * N), a + 1, N / 2);
        float s = 0; for (int i = a; i < b; ++i) s += std::max (0.0f, mag[(size_t) i] - prevMag[(size_t) i]);
        return s;
    }
    static float toDb (float energy, int n) { return 10.0f * std::log10 (energy / (float) std::max (1, n) + 1e-12f); }

    void analyse()
    {
        // window the last N samples
        for (int i = 0; i < N; ++i) buf[(size_t) i] = { ring[(size_t) ((ringPos + i) % N)] * win[(size_t) i], 0.0f };
        fft (buf);
        const float norm = 4.0f / (float) N;
        for (int i = 0; i < N / 2; ++i) mag[(size_t) i] = std::abs (buf[(size_t) i]) * norm;

        const float dt = 1.0f / (float) kFeatureRate;
        auto decay = [dt] (float ms) { return std::exp (-dt * 1000.0f / ms); };

        // spectrum bands, each levelled against its own slowly-falling peak so quiet tracks still move
        float total = 0;
        for (int b = 0; b < kBands; ++b)
        {
            float s = 0; const int a0 = edge[(size_t) b], a1 = edge[(size_t) b + 1];
            for (int i = a0; i < a1; ++i) s += mag[(size_t) i] * mag[(size_t) i];
            total += s;
            const float db = toDb (s, a1 - a0);
            const float v = std::clamp ((db + 72.0f) / 66.0f, 0.0f, 1.0f);
            bandMax[(size_t) b] = std::max (v, bandMax[(size_t) b] * decay (6000.0f));
            const float lv = std::clamp (v / std::max (0.35f, bandMax[(size_t) b]), 0.0f, 1.0f);
            float& sm = smBands[(size_t) b];
            sm = lv > sm ? sm + (lv - sm) * 0.6f : sm * decay (90.0f) + lv * (1.0f - decay (90.0f));
            out.bands[(size_t) b] = sm;
        }
        const float lvlDb = toDb (total, N / 2) + 30.0f;
        const float lvl = std::clamp ((lvlDb + 60.0f) / 60.0f, 0.0f, 1.0f);
        levelMax = std::max (lvl, levelMax * decay (8000.0f));
        const float levelNorm = std::clamp (lvl / std::max (0.3f, levelMax), 0.0f, 1.0f);
        out.level = out.level + (levelNorm - out.level) * (levelNorm > out.level ? 0.5f : 0.12f);

        // parts: attack (flux) for drums, energy for bass and voice
        // snare = body (150-350 Hz) AND crack (1.5-5 kHz) together; kick = lows rising more than the highs
        const float sBody = bandFlux (150, 350), sCrack = bandFlux (1500, 5000), low = bandFlux (35, 130), high = bandFlux (5000, 16000);
        const float fk = std::max (0.0f, low - 0.05f * high);
        const float fs2 = std::sqrt (sBody * sCrack + 1e-12f);
        const float fh = bandFlux (7000, 16000);
        const float fall = bandFlux (30, 16000);
        // a hit = flux well above its running average AND a fair share of its recent peak
        // (so leakage from a loud kick can't fire the snare), then a short lockout so one drum = one pulse
        auto pulse = [&] (float flux, int slot, float& env, float decayMs)
        {
            float& avg = fluxAvg[(size_t) slot];
            float& pk = fluxPeak[(size_t) slot];
            int& since = sinceHit[(size_t) slot];
            pk = std::max (flux, pk * decay (4000.0f));
            const float over = flux - 1.6f * avg;
            avg = avg * 0.985f + flux * 0.015f;
            ++since;
            float hit = std::clamp (over / (0.7f * pk + 1e-9f), 0.0f, 1.0f);
            hit = hit * hit * (3.0f - 2.0f * hit);   // soft knee: strong hits stay 1, weak ones fall away
            if (flux < 0.12f * pk) hit = 0;
            if (since < (int) (0.09 * kFeatureRate)) hit = std::min (hit, env);   // lockout: 90 ms
            else if (hit > 0.5f) since = 0;
            env = std::max (hit, env * decay (decayMs));
        };
        pulse (fk, 0, out.kick, 160.0f);
        pulse (fs2, 1, out.snare, 140.0f);
        pulse (fh, 2, out.hats, 70.0f);
        pulse (fall, 3, out.onset, 120.0f);

        const float eb = bandEnergy (40, 250), ev = bandEnergy (300, 3400);
        out.kickDb = std::clamp (toDb (bandEnergy (35, 130), 4) + 6.0f, -60.0f, 0.0f);
        out.bassDb = std::clamp (toDb (eb, 8) + 6.0f, -60.0f, 0.0f);
        out.snareDb = std::clamp (toDb (bandEnergy (180, 320) + bandEnergy (1500, 6000), 40) + 6.0f, -60.0f, 0.0f);
        out.hatsDb = std::clamp (toDb (bandEnergy (7000, 16000), 60) + 6.0f, -60.0f, 0.0f);
        out.voxDb = std::clamp (toDb (ev, 40) + 6.0f, -60.0f, 0.0f);
        auto envOf = [&] (float db, float& env, float rel)
        {
            const float v = std::clamp ((db + 54.0f) / 48.0f, 0.0f, 1.0f);
            env = v > env ? env + (v - env) * 0.5f : env * decay (rel) + v * (1.0f - decay (rel));
        };
        envOf (out.bassDb, out.bass, 220.0f);
        // the voice is mid energy that isn't a drum hit
        envOf (out.voxDb - 12.0f * out.snare, out.vox, 180.0f);

        // beat clock: host transport when there is one, else the onset pulse
        ++frames;
        if (extClock)
        {
            const double beats = extPpq;
            const int bi = (int) std::floor (beats);
            out.beatPhase = (float) (beats - bi);
            out.barPhase = (float) std::fmod (beats / 4.0, 1.0);
            if (bi != out.beatIndex) { out.beatIndex = bi; out.beat = 1.0f; }
            else out.beat *= decay (180.0f);
            out.bpm = (float) extBpm;
            extPpq += extBpm / 60.0 / kFeatureRate;   // advance between host updates
        }
        else
        {
            out.beat = std::max (out.kick, out.beat * decay (180.0f));
            out.beatPhase = std::fmod (out.beatPhase + out.bpm / 60.0f / (float) kFeatureRate, 1.0f);
        }
        std::swap (mag, prevMag);
    }

    double fs = 48000;
    int N = 2048, hop = 400, ringPos = 0, sinceHop = 0;
    long frames = 0;
    float inGain = 1.0f, levelMax = 1e-4f;
    std::vector<float> ring, win, mag, prevMag;
    std::vector<std::complex<float>> buf;
    std::array<int, kBands + 1> edge {};
    std::array<float, kBands> bandMax {}, smBands {};
    std::array<float, 4> fluxAvg {}, fluxPeak {};
    std::array<int, 4> sinceHit {};
    Features out;
    bool extClock = false; double extPpq = 0, extBpm = 120;
};

// ---------------------------------------------------------------- tempo for a whole clip
// onset autocorrelation over 70-180 BPM, then the beat grid offset with the most onsets on it
struct TempoResult { float bpm = 120; double firstBeatSec = 0; float confidence = 0; };

inline TempoResult estimateTempo (const std::vector<Features>& tl)
{
    TempoResult r;
    if (tl.size() < (size_t) (kFeatureRate * 4)) return r;
    std::vector<float> o (tl.size());
    for (size_t i = 0; i < tl.size(); ++i) o[i] = 0.6f * tl[i].kick + 0.3f * tl[i].snare + 0.4f * tl[i].onset;
    const float mean = std::accumulate (o.begin(), o.end(), 0.0f) / (float) o.size();
    for (auto& v : o) v -= mean;
    double best = -1e9; int bestLag = (int) (kFeatureRate * 0.5);
    for (int lag = (int) (kFeatureRate * 60.0 / 180.0); lag <= (int) (kFeatureRate * 60.0 / 70.0); ++lag)
    {
        double s = 0; for (size_t i = (size_t) lag; i < o.size(); ++i) s += o[i] * o[i - (size_t) lag];
        // also reward the double lag, so half/double tempo errors are rarer
        double s2 = 0; for (size_t i = (size_t) lag * 2; i < o.size(); ++i) s2 += o[i] * o[i - (size_t) lag * 2];
        const double score = s + 0.5 * s2;
        if (score > best) { best = score; bestLag = lag; }
    }
    // refine with parabolic interpolation
    r.bpm = (float) (60.0 * kFeatureRate / bestLag);
    // phase
    double bestP = -1e9; int bestOff = 0;
    for (int off = 0; off < bestLag; ++off)
    {
        double s = 0; for (size_t i = (size_t) off; i < o.size(); i += (size_t) bestLag) s += o[i];
        if (s > bestP) { bestP = s; bestOff = off; }
    }
    r.firstBeatSec = bestOff / kFeatureRate;
    double e = 0; for (auto v : o) e += v * v;
    r.confidence = (float) std::clamp (best / (e + 1e-9), 0.0, 1.0);
    return r;
}

// rewrite beat fields of a clip timeline from a fixed tempo grid
inline void applyBeatGrid (std::vector<Features>& tl, float bpm, double firstBeatSec)
{
    const double spb = 60.0 / bpm;
    int last = -1000; float beat = 0;
    for (size_t i = 0; i < tl.size(); ++i)
    {
        const double t = i / kFeatureRate;
        const double beats = (t - firstBeatSec) / spb;
        const int bi = (int) std::floor (beats);
        if (bi != last) { beat = 1.0f; last = bi; } else beat *= std::exp (-1000.0f / kFeatureRate / 180.0f);
        tl[i].beat = beat; tl[i].beatIndex = bi;
        tl[i].beatPhase = (float) (beats - std::floor (beats));
        tl[i].barPhase = (float) ((beats / 4.0) - std::floor (beats / 4.0));
        tl[i].bpm = bpm;
    }
}
} // namespace cntnt
