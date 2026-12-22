// Webcam / attached camera: live frames for the BODY layer, and "takes" recorded in sync with the clip.
#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#if JUCE_USE_CAMERA
 #include <juce_video/juce_video.h>
#endif
#include "Media.h"
#include <deque>

namespace cntnt
{
class CameraSource
#if JUCE_USE_CAMERA
    : private juce::CameraDevice::Listener, private juce::Thread
#endif
{
public:
    CameraSource();
    ~CameraSource();

    static juce::StringArray devices();
    // false + a reason when the camera can't be used here (e.g. a Mac DAW without camera permission)
    static bool allowedHere (juce::String& why);

    bool open (int index, juce::String& error);
    void close();
    bool isOpen() const;
    // newest frame; returns true when it changed since `serial`
    bool latest (juce::Image& out, int& serial);

    // record a take: frames go to an MP4 (video only) while the clip plays
    bool startTake (const juce::File& file, int fps, juce::String& error);
    juce::File stopTake();
    bool isRecording() const { return recording.load(); }

private:
#if JUCE_USE_CAMERA
    void imageReceived (const juce::Image& image) override;
    void run() override;
    std::unique_ptr<juce::CameraDevice> device;
#endif
    juce::CriticalSection lock;
    juce::Image frame; int frameSerial = 0;
    std::atomic<bool> recording { false };
    std::unique_ptr<VideoEncoder> encoder;
    juce::File takeFile; double takeStart = 0; int takeW = 0, takeH = 0;
    std::deque<std::pair<juce::Image, double>> queue;
    juce::WaitableEvent queued;
};
} // namespace cntnt
