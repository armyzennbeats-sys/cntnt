#include "Exporter.h"

using namespace juce;

namespace cntnt
{
bool Exporter::start (ExportJob j, String& err)
{
    if (busy()) { err = "An export is already running"; return false; }
    if (j.clip == nullptr || ! j.clip->ready.load()) { err = "Load a song or record one first: the export follows the clip"; return false; }
    const auto& pl = platforms()[(size_t) jlimit (0, (int) platforms().size() - 1, j.platform)];
    j.start = jlimit (0.0, jmax (0.0, j.clip->length() - 0.5), j.start);
    j.length = jlimit (0.5, j.clip->length() - j.start, j.length);
    if (j.length > pl.maxSeconds) j.length = pl.maxSeconds;   // the platform wouldn't take more
    if (! pl.allows60) j.fps = pl.fps;
    j.fps = j.fps >= 50 ? 60 : 30;
    if (! j.outFile.getParentDirectory().createDirectory()) { err = "Can't write to " + j.outFile.getParentDirectory().getFullPathName(); return false; }
    {
        const ScopedLock l (jobLock);
        job = std::move (j);
    }
    cancelled = false; prog = 0; error = {};
    state = Queued;
    return true;
}

bool Exporter::begin (OpenGLContext& ctx, String& err)
{
    const auto& pl = platforms()[(size_t) job.platform];
    W = pl.width; H = pl.height;
    totalFrames = jmax (1, (int) std::round (job.length * job.fps));
    frame = 0; audioWritten = 0;

    if (renderer == nullptr)
    {
        renderer = std::make_unique<Renderer> (ctx);
        if (! renderer->init (err)) { renderer.reset(); return false; }
    }
    renderer->setUserImage (job.userImage);

    // the section of audio at 48 kHz (what YouTube asks for; TikTok and Instagram take it too)
    const auto& c = *job.clip;
    const int srcRate = roundToInt (c.sampleRate);
    audioRate = 48000.0;
    const int srcStart = (int) (job.start * c.sampleRate), srcLen = jmin (c.audio.getNumSamples() - srcStart, (int) std::ceil (job.length * c.sampleRate));
    const int outLen = (int) std::round (job.length * audioRate);
    audio.setSize (2, outLen); audio.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* src = c.audio.getReadPointer (jmin (ch, c.audio.getNumChannels() - 1)) + srcStart;
        if (roundToInt (audioRate) == srcRate) audio.copyFrom (ch, 0, src, jmin (srcLen, outLen));
        else
        {
            LagrangeInterpolator li;
            li.process (c.sampleRate / audioRate, src, audio.getWritePointer (ch), outLen, srcLen, 0);
        }
    }
    // short fades so the clip doesn't click at the cut
    const int fade = jmin (outLen / 4, (int) (audioRate * 0.012));
    audio.applyGainRamp (0, fade, 0.0f, 1.0f);
    audio.applyGainRamp (outLen - fade, fade, 1.0f, 0.0f);

    EncoderSettings s;
    s.width = W; s.height = H; s.fps = job.fps;
    s.videoKbps = videoKbpsFor (pl, job.fps, job.length);
    s.audioKbps = jmin (pl.audioKbps, 320);
    s.sampleRate = audioRate; s.channels = 2; s.hasAudio = true;
    enc = VideoEncoder::create();
    if (! enc->open (job.outFile, s, err)) { enc.reset(); return false; }

    dec.reset();
    if (job.bodyVideo.existsAsFile())
    {
        dec = VideoDecoder::create();
        String e2;
        if (! dec->open (job.bodyVideo, decInfo, e2)) dec.reset();   // export goes on without it
    }
    pixels.assign ((size_t) W * (size_t) H * 4, 0);
    return true;
}

void Exporter::writeAudioUpTo (double seconds)
{
    const int64 target = jmin ((int64) audio.getNumSamples(), (int64) std::round (seconds * audioRate));
    if (target <= audioWritten) return;
    const int n = (int) (target - audioWritten);
    HeapBlock<float> inter ((size_t) n * 2);
    for (int i = 0; i < n; ++i)
    {
        inter[(size_t) i * 2]     = audio.getSample (0, (int) audioWritten + i);
        inter[(size_t) i * 2 + 1] = audio.getSample (1, (int) audioWritten + i);
    }
    enc->addAudio (inter, n);
    audioWritten = target;
}

bool Exporter::step (OpenGLContext& ctx, AudioProcessorValueTreeState& apvts, double budgetMs)
{
    if (state.load() == Queued)
    {
        String err;
        const ScopedLock l (jobLock);
        if (! begin (ctx, err)) { finish (false, err); return false; }
        state = Running;
    }
    if (state.load() != Running) return false;
    if (cancelled.load()) { finish (false, "Cancelled"); return false; }

    const double t0 = Time::getMillisecondCounterHiRes();
    const auto& pl = platforms()[(size_t) job.platform];
    std::array<float, 2048> wave {};
    do
    {
        const double tSection = frame / (double) job.fps;
        const double tClip = job.start + tSection;
        const Features f = job.clip->featuresAt (tClip);
        job.clip->waveAt (tClip, wave.data());
        VisualState vs = buildVisualState (apvts, job.text, f, tClip);
        applyLayout (vs, apvts, job.tiles, pl.safe, false, f.beatIndex);

        MediaFrame mf;
        if (dec != nullptr && (vs.body == BodyVideo || vs.body == BodyCamera))
        {
            double vt = job.bodyVideoOffset + tSection;
            if (decInfo.duration > 0.2) vt = std::fmod (vt, decInfo.duration);   // loop a short clip
            if (dec->frameAt (vt, bodyFrame)) { mf.image = &bodyFrame; mf.changed = true; }
        }
        renderer->render (vs, f, tClip, wave.data(), mf, W, H, false);
        renderer->readPixels (pixels.data(), W, H);
        if (frame == jmin (totalFrames - 1, (int) (job.fps * 1.5)))
        {
            // cover picture: a frame 1.5 s in, after the intro animation has settled
            Image img (Image::ARGB, W, H, false);
            Image::BitmapData bd (img, Image::BitmapData::writeOnly);
            for (int y = 0; y < H; ++y)
            {
                auto* row = (uint8*) bd.getLinePointer (y);
                std::memcpy (row, pixels.data() + (size_t) y * (size_t) W * 4, (size_t) W * 4);
                for (int x = 0; x < W; ++x) row[x * 4 + 3] = 255;
            }
            cover = job.outFile.withFileExtension ("jpg");
            cover.deleteFile();
            FileOutputStream os (cover);
            JPEGImageFormat jf; jf.setQuality (0.92f);
            if (os.openedOk()) jf.writeImageToStream (img, os);
        }
        if (! enc->addFrame (pixels.data())) { finish (false, "The video encoder stopped at frame " + String (frame)); return false; }
        ++frame;
        writeAudioUpTo (frame / (double) job.fps);
        prog = (float) frame / (float) totalFrames;
    }
    while (frame < totalFrames && Time::getMillisecondCounterHiRes() - t0 < budgetMs);

    if (frame >= totalFrames)
    {
        writeAudioUpTo (job.length + 1.0);
        String err;
        const bool ok = enc->finish (err);
        enc.reset();
        finish (ok, err);
        return false;
    }
    return true;
}

void Exporter::finish (bool ok, const String& err)
{
    if (enc) { String e; enc->finish (e); enc.reset(); }
    dec.reset();
    pixels.clear(); pixels.shrink_to_fit();
    audio.setSize (0, 0);
    if (ok) { result = job.outFile; error = {}; state = Done; prog = 1; }
    else
    {
        job.outFile.deleteFile();
        error = err;
        state = cancelled.load() ? Cancelled : Failed;
    }
    job.clip.reset();
    ++serial;
}
} // namespace cntnt
