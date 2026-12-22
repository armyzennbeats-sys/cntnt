// The clip: audio captured from the DAW (REC) or loaded from a file, the section picked for the
// video (in/out), and its analysis timeline (so preview and export look the same).
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "Analysis.h"
#include <atomic>
#include <mutex>

namespace cntnt
{
class Clip
{
public:
    // ----- written once by the loader/analyser thread, read by everyone after `ready` is true
    juce::AudioBuffer<float> audio;        // stereo
    double sampleRate = 48000;
    juce::String name;
    juce::File sourceFile;                 // empty when captured from the DAW
    std::vector<Features> timeline;        // kFeatureRate per second, whole clip
    std::vector<float> peaks;              // 2048 waveform peaks for the UI
    float bpm = 120; double firstBeat = 0;
    std::atomic<bool> ready { false };

    double length() const { return audio.getNumSamples() / sampleRate; }

    Features featuresAt (double t) const
    {
        if (timeline.size() < 2) return {};
        const double i = juce::jlimit (0.0, (double) timeline.size() - 1.001, t * kFeatureRate);
        const size_t a = (size_t) i;
        return lerp (timeline[a], timeline[a + 1], (float) (i - (double) a));
    }
    // 1024 stereo samples ending at t, interleaved, for the scope
    void waveAt (double t, float* out) const
    {
        const int n = audio.getNumSamples(), end = (int) (t * sampleRate);
        for (int i = 0; i < 1024; ++i)
        {
            const int k = end - 1024 + i;
            const bool ok = k >= 0 && k < n;
            out[i * 2] = ok ? audio.getSample (0, k) : 0.0f;
            out[i * 2 + 1] = ok ? audio.getSample (juce::jmin (1, audio.getNumChannels() - 1), k) : 0.0f;
        }
    }

    // analyse the whole clip (any thread). Uses the tempo the host gave if bpmHint > 0.
    void analyse (float bpmHint = 0, double firstBeatHint = -1)
    {
        Analyzer a; a.prepare (sampleRate);
        timeline.clear(); timeline.reserve ((size_t) (length() * kFeatureRate) + 4);
        std::vector<float> mono ((size_t) audio.getNumSamples());
        const int nc = audio.getNumChannels();
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            float s = 0; for (int c = 0; c < nc; ++c) s += audio.getSample (c, i);
            mono[(size_t) i] = s / (float) juce::jmax (1, nc);
        }
        a.push (mono.data(), (int) mono.size(), [&] (const Features& f) { timeline.push_back (f); });
        if (bpmHint > 0) { bpm = bpmHint; firstBeat = firstBeatHint >= 0 ? firstBeatHint : 0; }
        else { auto tr = estimateTempo (timeline); bpm = tr.bpm; firstBeat = tr.firstBeatSec; }
        applyBeatGrid (timeline, bpm, firstBeat);
        peaks.assign (2048, 0.0f);
        const int per = juce::jmax (1, (int) mono.size() / 2048);
        for (int p = 0; p < 2048; ++p)
        {
            float m = 0; for (int i = p * per; i < juce::jmin ((int) mono.size(), (p + 1) * per); ++i) m = juce::jmax (m, std::abs (mono[(size_t) i]));
            peaks[(size_t) p] = m;
        }
        ready.store (true);
    }

    // load any audio file JUCE can read (wav, aiff, flac, ogg, mp3; m4a/aac where the OS decoder has it)
    static std::shared_ptr<Clip> load (const juce::File& f, juce::String& error)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr) { error = "Can't read " + f.getFileName(); return nullptr; }
        if (r->lengthInSamples > (juce::int64) (r->sampleRate * 60 * 15)) { error = f.getFileName() + " is longer than 15 minutes"; return nullptr; }
        auto c = std::make_shared<Clip>();
        c->sampleRate = r->sampleRate; c->name = f.getFileNameWithoutExtension(); c->sourceFile = f;
        c->audio.setSize (2, (int) r->lengthInSamples);
        r->read (&c->audio, 0, (int) r->lengthInSamples, 0, true, true);
        if (r->numChannels == 1) c->audio.copyFrom (1, 0, c->audio, 0, 0, c->audio.getNumSamples());
        return c;
    }
};
} // namespace cntnt
