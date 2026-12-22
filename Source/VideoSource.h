// Preview playback of a video for the BODY layer: decodes on its own thread, following the time
// the window asks for, so the picture never stalls drawing.
#pragma once
#include "Media.h"
#include <juce_events/juce_events.h>

namespace cntnt
{
class VideoSource : private juce::Thread
{
public:
    VideoSource() : juce::Thread ("CNTNT video") {}
    ~VideoSource() override { close(); }

    bool open (const juce::File& f, juce::String& error)
    {
        close();
        auto d = VideoDecoder::create();
        VideoInfo vi;
        if (! d->open (f, vi, error)) return false;
        dec = std::move (d); info = vi; file = f;
        startThread();
        return true;
    }
    void close() { stopThread (3000); dec.reset(); file = juce::File(); const juce::ScopedLock l (lock); frame = {}; }
    bool isOpen() const { return dec != nullptr; }
    const VideoInfo& getInfo() const { return info; }
    juce::File getFile() const { return file; }

    void setTime (double seconds) { wanted.store (seconds); wake.signal(); }
    bool latest (juce::Image& out, int& serial)
    {
        const juce::ScopedLock l (lock);
        if (! frame.isValid() || serial == frameSerial) return false;
        out = frame; serial = frameSerial; return true;
    }

private:
    void run() override
    {
        double last = -1;
        while (! threadShouldExit())
        {
            double t = wanted.load();
            if (info.duration > 0.2) t = std::fmod (juce::jmax (0.0, t), info.duration);
            if (std::abs (t - last) > 0.5 / juce::jmax (1.0, info.fps))
            {
                juce::Image img;
                if (dec->frameAt (t, img))
                {
                    const juce::ScopedLock l (lock);
                    frame = img; ++frameSerial;
                }
                last = t;
            }
            else wake.wait (8);
        }
    }

    std::unique_ptr<VideoDecoder> dec;
    VideoInfo info; juce::File file;
    std::atomic<double> wanted { 0 };
    juce::WaitableEvent wake;
    juce::CriticalSection lock;
    juce::Image frame; int frameSerial = 0;
};
} // namespace cntnt
