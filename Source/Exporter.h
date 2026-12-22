// Export: renders the chosen section of the clip frame by frame with the same renderer as the
// preview, at the platform's size, and writes an H.264 + AAC MP4 plus a cover picture.
// It runs on the OpenGL thread in small slices so the window keeps drawing while it works.
#pragma once
#include "Renderer.h"
#include "Media.h"
#include "Clip.h"
#include "Params.h"
#include "Platforms.h"
#include <atomic>

namespace cntnt
{
struct ExportJob
{
    juce::File outFile;
    int platform = 0, fps = 30;
    double start = 0, length = 15;             // seconds into the clip
    std::shared_ptr<Clip> clip;
    juce::File bodyVideo;                      // Video body: the clip to play; Camera body: the take
    double bodyVideoOffset = 0;                // seconds into bodyVideo at the export's first frame
    juce::Image userImage;
    TextContent text;
    std::vector<GridTile> tiles;
};

class Exporter
{
public:
    // message thread: check and queue a job (the GL thread picks it up)
    bool start (ExportJob job, juce::String& error);
    void cancel() { cancelled = true; }
    bool busy() const { return state.load() == Running || state.load() == Queued; }
    float progress() const { return prog.load(); }

    // GL thread: do up to `budgetMs` of work. Returns true while there is more to do.
    bool step (juce::OpenGLContext& ctx, juce::AudioProcessorValueTreeState& apvts, double budgetMs);
    void releaseGL() { renderer.reset(); }

    // results (read after finished() flips)
    enum State { Idle, Queued, Running, Done, Failed, Cancelled };
    std::atomic<int> state { Idle };
    juce::File result, cover; juce::String error;
    int finishedSerial() const { return serial.load(); }

    static double estimateMB (const Platform& pl, int fps, double seconds)
    {
        return (videoKbpsFor (pl, fps, seconds) + pl.audioKbps) * seconds / 8000.0;
    }

private:
    bool begin (juce::OpenGLContext& ctx, juce::String& err);
    void finish (bool ok, const juce::String& err);
    void writeAudioUpTo (double seconds);

    ExportJob job;
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<VideoEncoder> enc;
    std::unique_ptr<VideoDecoder> dec; VideoInfo decInfo; juce::Image bodyFrame;
    std::vector<juce::uint8> pixels;
    juce::AudioBuffer<float> audio;            // the section, at the encoder's rate
    double audioRate = 48000; juce::int64 audioWritten = 0;
    int frame = 0, totalFrames = 0, W = 0, H = 0;
    std::atomic<float> prog { 0 };
    std::atomic<bool> cancelled { false };
    std::atomic<int> serial { 0 };
    juce::CriticalSection jobLock;
};
} // namespace cntnt
