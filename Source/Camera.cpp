#include "Camera.h"
#include "PluginProcessor.h"

using namespace juce;

namespace cntnt
{
#if JUCE_MAC
bool macHostMayUseCamera();   // CameraMac.mm
#endif

#if JUCE_USE_CAMERA
CameraSource::CameraSource() : Thread ("CNTNT take writer") {}
CameraSource::~CameraSource() { close(); }

StringArray CameraSource::devices() { return CameraDevice::getAvailableDevices(); }

bool CameraSource::allowedHere (String& why)
{
   #if JUCE_MAC
    if (! CntntProcessor::isStandalone() && ! macHostMayUseCamera())
    {
        why = "This DAW isn't allowed to use the camera on macOS. Open the CNTNT app (standalone) to film, then load the take here as a video.";
        return false;
    }
   #endif
    juce::ignoreUnused (why);
    return true;
}

bool CameraSource::open (int index, String& error)
{
    close();
    if (! allowedHere (error)) return false;
    device.reset (CameraDevice::openDevice (index, 640, 360, 1920, 1080, true));
    if (device == nullptr)
    {
        error = "Couldn't open the camera.";
       #if JUCE_WINDOWS
        error += " Check Settings > Privacy & security > Camera: \"Let desktop apps access your camera\" must be on.";
       #endif
        return false;
    }
    device->addListener (this);
    return true;
}

void CameraSource::close()
{
    if (recording.load()) stopTake();
    if (device) { device->removeListener (this); device.reset(); }
}

bool CameraSource::isOpen() const { return device != nullptr; }

void CameraSource::imageReceived (const Image& image)
{
    {
        const ScopedLock l (lock);
        frame = image.createCopy();
        ++frameSerial;
    }
    if (recording.load())
    {
        const double t = Time::getMillisecondCounterHiRes() * 0.001 - takeStart;
        const ScopedLock l (lock);
        if (queue.size() < 90) queue.emplace_back (image.createCopy(), t);   // drop frames rather than grow without limit
        queued.signal();
    }
}

bool CameraSource::latest (Image& out, int& serial)
{
    const ScopedLock l (lock);
    if (! frame.isValid() || serial == frameSerial) return false;
    out = frame; serial = frameSerial;
    return true;
}

bool CameraSource::startTake (const File& file, int fps, String& error)
{
    if (device == nullptr) { error = "Open the camera first"; return false; }
    Image first;
    { const ScopedLock l (lock); first = frame; }
    if (! first.isValid()) { error = "The camera hasn't sent a picture yet"; return false; }
    takeW = first.getWidth() & ~1; takeH = first.getHeight() & ~1;
    encoder = VideoEncoder::create();
    EncoderSettings s; s.width = takeW; s.height = takeH; s.fps = fps; s.videoKbps = 12000; s.hasAudio = false;
    if (! encoder->open (file, s, error)) { encoder.reset(); return false; }
    takeFile = file;
    { const ScopedLock l (lock); queue.clear(); }
    takeStart = Time::getMillisecondCounterHiRes() * 0.001;
    recording.store (true);
    startThread();
    return true;
}

File CameraSource::stopTake()
{
    if (! recording.load()) return {};
    recording.store (false);
    queued.signal();
    stopThread (5000);
    String err;
    if (encoder) encoder->finish (err);
    encoder.reset();
    return takeFile;
}

void CameraSource::run()
{
    std::vector<uint8> bgra ((size_t) takeW * (size_t) takeH * 4);
    while (! threadShouldExit())
    {
        std::pair<Image, double> item;
        {
            const ScopedLock l (lock);
            if (! queue.empty()) { item = std::move (queue.front()); queue.pop_front(); }
        }
        if (! item.first.isValid())
        {
            if (! recording.load()) break;
            queued.wait (50);
            continue;
        }
        Image img = item.first.convertedToFormat (Image::ARGB);
        Image::BitmapData bd (img, Image::BitmapData::readOnly);
        for (int y = 0; y < takeH; ++y)
            std::memcpy (bgra.data() + (size_t) y * (size_t) takeW * 4, bd.getLinePointer (jmin (y, img.getHeight() - 1)), (size_t) takeW * 4);
        encoder->addFrameAt (bgra.data(), item.second);
    }
}
#else
CameraSource::CameraSource() {}
CameraSource::~CameraSource() {}
StringArray CameraSource::devices() { return {}; }
bool CameraSource::allowedHere (String& why) { why = "No camera support on this system"; return false; }
bool CameraSource::open (int, String& error) { error = "No camera support on this system"; return false; }
void CameraSource::close() {}
bool CameraSource::isOpen() const { return false; }
bool CameraSource::latest (Image&, int&) { return false; }
bool CameraSource::startTake (const File&, int, String& error) { error = "No camera support on this system"; return false; }
File CameraSource::stopTake() { return {}; }
#endif
} // namespace cntnt
