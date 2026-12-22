// Video in and out, using what each OS already has:
//   Windows: Media Foundation (H.264 + AAC MP4)    macOS: AVFoundation    Linux (dev/tests): the ffmpeg program
#pragma once
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>

namespace cntnt
{
struct EncoderSettings
{
    int width = 1080, height = 1920, fps = 30;
    int videoKbps = 10000, audioKbps = 256;
    double sampleRate = 48000; int channels = 2;
    bool hasAudio = true;
};

class VideoEncoder
{
public:
    virtual ~VideoEncoder() = default;
    virtual bool open (const juce::File& file, const EncoderSettings& s, juce::String& error) = 0;
    // one frame, top-down BGRA (width * 4 bytes per row); frames are timed by their index
    virtual bool addFrame (const juce::uint8* bgra) = 0;
    // interleaved float audio, any length; call in order alongside the frames
    virtual bool addAudio (const float* interleaved, int numFrames) = 0;
    // a frame with its own time in seconds (camera takes arrive unevenly)
    virtual bool addFrameAt (const juce::uint8* bgra, double seconds) { juce::ignoreUnused (seconds); return addFrame (bgra); }
    virtual bool finish (juce::String& error) = 0;
    static std::unique_ptr<VideoEncoder> create();
};

struct VideoInfo { int width = 0, height = 0; double duration = 0, fps = 30; bool hasAudio = false; int rotation = 0; };

// phone videos are often stored sideways with a rotation flag: turn the decoded frame upright
inline juce::Image rotateUpright (const juce::Image& src, int degrees)
{
    degrees = ((degrees % 360) + 360) % 360;
    if (degrees == 0 || ! src.isValid()) return src;
    const bool swap = degrees == 90 || degrees == 270;
    juce::Image out (juce::Image::ARGB, swap ? src.getHeight() : src.getWidth(), swap ? src.getWidth() : src.getHeight(), false);
    juce::Image::BitmapData s (src, juce::Image::BitmapData::readOnly), d (out, juce::Image::BitmapData::writeOnly);
    const int w = src.getWidth(), h = src.getHeight();
    for (int y = 0; y < h; ++y)
    {
        auto* row = (const juce::uint32*) s.getLinePointer (y);
        for (int x = 0; x < w; ++x)
        {
            int dx, dy;
            if (degrees == 90) { dx = h - 1 - y; dy = x; }
            else if (degrees == 180) { dx = w - 1 - x; dy = h - 1 - y; }
            else { dx = y; dy = w - 1 - x; }
            ((juce::uint32*) d.getLinePointer (dy))[dx] = row[x];
        }
    }
    return out;
}

class VideoDecoder
{
public:
    virtual ~VideoDecoder() = default;
    virtual bool open (const juce::File& file, VideoInfo& info, juce::String& error) = 0;
    // the frame showing at `seconds` (fast when called with increasing times). Returns an ARGB image.
    virtual bool frameAt (double seconds, juce::Image& out) = 0;
    // the whole soundtrack as float stereo at the given rate (false if there is none)
    virtual bool readAudio (double sampleRate, juce::AudioBuffer<float>& out) { juce::ignoreUnused (sampleRate, out); return false; }
    static std::unique_ptr<VideoDecoder> create();
};
} // namespace cntnt
