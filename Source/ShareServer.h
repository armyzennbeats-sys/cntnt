// "Send to phone": serves the exported video on the local Wi-Fi with a CNTNT page, reached by a QR code.
// Only someone with the link (it carries a random key) can open it, and it stops when CNTNT closes.
#pragma once
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <atomic>

namespace cntnt
{
class ShareServer : private juce::Thread
{
public:
    ShareServer() : juce::Thread ("CNTNT share") {}
    ~ShareServer() override { stop(); }

    // start sharing `video`; returns the address to open on the phone (empty on failure)
    juce::String share (const juce::File& video, const juce::String& title, const juce::String& platformName, const juce::String& uploadHint);
    void stop();
    bool isRunning() const { return isThreadRunning(); }
    juce::String url() const { return address; }
    std::atomic<int> downloads { 0 };

    static juce::String lanAddress();                       // this computer's Wi-Fi / LAN IPv4
    static juce::Image qrImage (const juce::String& text, int moduleSize = 8);

private:
    void run() override;
    void handle (juce::StreamingSocket& s);
    juce::String page() const;

    std::unique_ptr<juce::StreamingSocket> listener;
    juce::File file; juce::String title, platform, hint, key, address;
    int port = 0;
    std::atomic<int> workers { 0 };
    std::atomic<bool> running { false };
    juce::CriticalSection lock;
};
} // namespace cntnt
