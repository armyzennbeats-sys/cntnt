// Checks the OS video encoder and decoder: writes a test pattern with a tone, reads it back,
// and checks size, length, orientation, colour and sound. Exit code 0 = pass.
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Media.h"
#include <cstdio>

using namespace juce;
using namespace cntnt;

static int fails = 0;
static void check (bool ok, const String& what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8()); if (! ok) ++fails; }

// quadrants: top-left red, top-right green, bottom-left blue, bottom-right white
static void pattern (uint8* px, int w, int h, int frame)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            uint8* p = px + ((size_t) y * (size_t) w + (size_t) x) * 4;   // B G R A
            const bool right = x >= w / 2, bottom = y >= h / 2;
            uint8 r = 0, g = 0, b = 0;
            if (! right && ! bottom) r = 230;
            else if (right && ! bottom) g = 230;
            else if (! right && bottom) b = 230;
            else r = g = b = 230;
            if (std::abs (x - (frame * 7) % w) < 6) r = g = b = 0;   // a moving bar
            p[0] = b; p[1] = g; p[2] = r; p[3] = 255;
        }
}

static Colour sample (const Image& img, float fx, float fy)
{
    // average a small patch
    int r = 0, g = 0, b = 0, n = 0;
    const int cx = (int) (fx * img.getWidth()), cy = (int) (fy * img.getHeight());
    for (int y = cy - 4; y <= cy + 4; ++y) for (int x = cx - 4; x <= cx + 4; ++x)
    { auto c = img.getPixelAt (x, y); r += c.getRed(); g += c.getGreen(); b += c.getBlue(); ++n; }
    return Colour ((uint8) (r / n), (uint8) (g / n), (uint8) (b / n));
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File out = argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File::getSpecialLocation (File::tempDirectory).getChildFile ("cntnt_mediatest.mp4");
    out.deleteFile();
    const int W = 540, H = 960, fps = 30; const double secs = 3.0, sr = 48000;

    {
        auto enc = VideoEncoder::create();
        EncoderSettings s; s.width = W; s.height = H; s.fps = fps; s.videoKbps = 6000; s.audioKbps = 192; s.sampleRate = sr;
        String err;
        check (enc->open (out, s, err), "encoder opens " + err);
        std::vector<uint8> px ((size_t) W * H * 4);
        const int frames = (int) (secs * fps), perFrame = (int) (sr / fps);
        std::vector<float> audio ((size_t) perFrame * 2);
        bool ok = true;
        for (int f = 0; f < frames; ++f)
        {
            pattern (px.data(), W, H, f);
            ok &= enc->addFrame (px.data());
            for (int i = 0; i < perFrame; ++i)
            {
                const float v = 0.5f * std::sin (2.0f * MathConstants<float>::pi * 440.0f * (float) (f * perFrame + i) / (float) sr);
                audio[(size_t) i * 2] = v; audio[(size_t) i * 2 + 1] = v;
            }
            ok &= enc->addAudio (audio.data(), perFrame);
        }
        check (ok, "all frames and audio accepted");
        check (enc->finish (err), "encoder finishes " + err);
    }
    check (out.existsAsFile() && out.getSize() > 10000, "file written (" + String (out.getSize()) + " bytes)");

    auto dec = VideoDecoder::create();
    VideoInfo vi; String err;
    check (dec->open (out, vi, err), "decoder opens " + err);
    check (vi.width == W && vi.height == H, "size " + String (vi.width) + "x" + String (vi.height));
    check (std::abs (vi.duration - secs) < 0.2, "duration " + String (vi.duration, 3));
    check (vi.hasAudio, "has audio");
    Image img;
    check (dec->frameAt (1.5, img) && img.isValid(), "frame at 1.5 s");
    if (img.isValid())
    {
        auto near = [] (Colour c, int r, int g, int b) { return std::abs (c.getRed() - r) < 50 && std::abs (c.getGreen() - g) < 50 && std::abs (c.getBlue() - b) < 50; };
        const auto tl = sample (img, 0.25f, 0.25f), tr = sample (img, 0.75f, 0.25f), bl = sample (img, 0.25f, 0.75f), br = sample (img, 0.75f, 0.75f);
        check (near (tl, 230, 0, 0), "top-left red " + tl.toDisplayString (false));
        check (near (tr, 0, 230, 0), "top-right green " + tr.toDisplayString (false));
        check (near (bl, 0, 0, 230), "bottom-left blue " + bl.toDisplayString (false));
        check (near (br, 230, 230, 230), "bottom-right white " + br.toDisplayString (false));
    }
    Image early, late;
    check (dec->frameAt (0.2, early) && dec->frameAt (2.5, late), "seek back and forth");
    AudioBuffer<float> a;
    if (dec->readAudio (48000, a))
    {
        check (std::abs (a.getNumSamples() / 48000.0 - secs) < 0.2, "audio length " + String (a.getNumSamples() / 48000.0, 3));
        const float rms = a.getRMSLevel (0, a.getNumSamples() / 4, a.getNumSamples() / 2);
        check (rms > 0.25f && rms < 0.45f, "audio level (rms " + String (rms, 3) + ", expect 0.354)");
    }
    else check (false, "audio reads back");
    std::printf ("%s: %d failed\n", fails == 0 ? "MEDIA OK" : "MEDIA BROKEN", fails);
    return fails == 0 ? 0 : 1;
}
