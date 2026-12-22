// Windows: Media Foundation. Sink Writer for H.264 + AAC MP4, Source Reader for import.
#include <juce_audio_basics/juce_audio_basics.h>
#include "Media.h"
#if JUCE_WINDOWS
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>
#pragma comment (lib, "mfplat.lib")
#pragma comment (lib, "mfreadwrite.lib")
#pragma comment (lib, "mfuuid.lib")
#pragma comment (lib, "ole32.lib")

namespace cntnt
{
template <class T> static void safeRelease (T*& p) { if (p) { p->Release(); p = nullptr; } }

struct MFScope
{
    MFScope()  { comOk = SUCCEEDED (CoInitializeEx (nullptr, COINIT_MULTITHREADED)); started = SUCCEEDED (MFStartup (MF_VERSION, MFSTARTUP_FULL)); }
    ~MFScope() { if (started) MFShutdown(); if (comOk) CoUninitialize(); }
    bool comOk = false, started = false;
};

static juce::String hrText (HRESULT hr) { return "Media Foundation error 0x" + juce::String::toHexString ((int) hr); }

class MFEncoder : public VideoEncoder
{
public:
    bool open (const juce::File& f, const EncoderSettings& s, juce::String& error) override
    {
        set = s;
        if (! mf.started) { error = "Media Foundation is not available on this PC"; return false; }
        f.deleteFile();
        IMFAttributes* attr = nullptr;
        MFCreateAttributes (&attr, 2);
        attr->SetUINT32 (MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
        attr->SetUINT32 (MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
        HRESULT hr = MFCreateSinkWriterFromURL (f.getFullPathName().toWideCharPointer(), nullptr, attr, &writer);
        safeRelease (attr);
        if (FAILED (hr)) { error = "Can't create " + f.getFileName() + " (" + hrText (hr) + ")"; return false; }

        // video out: H.264 High
        IMFMediaType* out = nullptr; MFCreateMediaType (&out);
        out->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Video);
        out->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_H264);
        out->SetUINT32 (MF_MT_AVG_BITRATE, (UINT32) s.videoKbps * 1000);
        out->SetUINT32 (MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        out->SetUINT32 (MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        MFSetAttributeSize (out, MF_MT_FRAME_SIZE, (UINT32) s.width, (UINT32) s.height);
        MFSetAttributeRatio (out, MF_MT_FRAME_RATE, (UINT32) s.fps, 1);
        MFSetAttributeRatio (out, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        hr = writer->AddStream (out, &vStream);
        safeRelease (out);
        if (FAILED (hr)) { error = "No H.264 encoder (" + hrText (hr) + ")"; return false; }
        // video in: 32-bit RGB, top-down (positive stride); the writer adds the colour converter
        IMFMediaType* in = nullptr; MFCreateMediaType (&in);
        in->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Video);
        in->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_RGB32);
        in->SetUINT32 (MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        in->SetUINT32 (MF_MT_DEFAULT_STRIDE, (UINT32) (s.width * 4));
        MFSetAttributeSize (in, MF_MT_FRAME_SIZE, (UINT32) s.width, (UINT32) s.height);
        MFSetAttributeRatio (in, MF_MT_FRAME_RATE, (UINT32) s.fps, 1);
        MFSetAttributeRatio (in, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        hr = writer->SetInputMediaType (vStream, in, nullptr);
        safeRelease (in);
        if (FAILED (hr)) { error = "The H.264 encoder rejected the picture format (" + hrText (hr) + ")"; return false; }

        if (s.hasAudio)
        {
            // AAC-LC: Windows' encoder takes 44.1/48 kHz and 96/128/160/192 kbps
            const UINT32 sr = s.sampleRate >= 47000 ? 48000 : 44100;
            const int kbps = s.audioKbps >= 192 ? 192 : s.audioKbps >= 160 ? 160 : s.audioKbps >= 128 ? 128 : 96;
            IMFMediaType* ao = nullptr; MFCreateMediaType (&ao);
            ao->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            ao->SetGUID (MF_MT_SUBTYPE, MFAudioFormat_AAC);
            ao->SetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
            ao->SetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, sr);
            ao->SetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, 2);
            ao->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, (UINT32) kbps * 1000 / 8);
            ao->SetUINT32 (MF_MT_AAC_PAYLOAD_TYPE, 0);
            hr = writer->AddStream (ao, &aStream);
            safeRelease (ao);
            if (FAILED (hr)) { error = "No AAC encoder (" + hrText (hr) + ")"; return false; }
            IMFMediaType* ai = nullptr; MFCreateMediaType (&ai);
            ai->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            ai->SetGUID (MF_MT_SUBTYPE, MFAudioFormat_PCM);
            ai->SetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
            ai->SetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, sr);
            ai->SetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, 2);
            ai->SetUINT32 (MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
            ai->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, sr * 4);
            hr = writer->SetInputMediaType (aStream, ai, nullptr);
            safeRelease (ai);
            if (FAILED (hr)) { error = "The AAC encoder rejected the audio format (" + hrText (hr) + ")"; return false; }
            outRate = sr;
            resampleRatio = s.sampleRate / (double) sr;
        }
        hr = writer->BeginWriting();
        if (FAILED (hr)) { error = "Can't start writing (" + hrText (hr) + ")"; return false; }
        return true;
    }

    bool addFrame (const juce::uint8* bgra) override
    {
        return addFrameAt (bgra, (double) frameIndex / set.fps);
    }
    bool addFrameAt (const juce::uint8* bgra, double seconds) override
    {
        const DWORD size = (DWORD) (set.width * set.height * 4);
        IMFMediaBuffer* buf = nullptr;
        if (FAILED (MFCreateMemoryBuffer (size, &buf))) return false;
        BYTE* dst = nullptr; buf->Lock (&dst, nullptr, nullptr);
        std::memcpy (dst, bgra, size);
        buf->Unlock(); buf->SetCurrentLength (size);
        IMFSample* smp = nullptr; MFCreateSample (&smp);
        smp->AddBuffer (buf);
        const LONGLONG t = (LONGLONG) std::llround (seconds * 1.0e7);
        smp->SetSampleTime (t);
        smp->SetSampleDuration ((LONGLONG) (1.0e7 / set.fps));
        const HRESULT hr = writer->WriteSample (vStream, smp);
        safeRelease (smp); safeRelease (buf);
        ++frameIndex;
        return SUCCEEDED (hr);
    }

    bool addAudio (const float* x, int n) override
    {
        if (! set.hasAudio || n <= 0) return true;
        // linear resample to the encoder's rate if needed, convert to 16-bit
        std::vector<int16_t> pcm;
        if (std::abs (resampleRatio - 1.0) < 1e-9)
        {
            pcm.resize ((size_t) n * 2);
            for (int i = 0; i < n; ++i)
                for (int c = 0; c < 2; ++c)
                    pcm[(size_t) i * 2 + (size_t) c] = (int16_t) juce::jlimit (-32768, 32767, (int) std::lround (x[i * set.channels + juce::jmin (c, set.channels - 1)] * 32767.0f));
        }
        else
        {
            pending.insert (pending.end(), x, x + (size_t) n * (size_t) set.channels);
            const int have = (int) (pending.size() / (size_t) set.channels);
            while (resamplePos + 1 < have)
            {
                const int i0 = (int) resamplePos; const float fr = (float) (resamplePos - i0);
                for (int c = 0; c < 2; ++c)
                {
                    const int ch = juce::jmin (c, set.channels - 1);
                    const float a = pending[(size_t) i0 * (size_t) set.channels + (size_t) ch], b = pending[(size_t) (i0 + 1) * (size_t) set.channels + (size_t) ch];
                    pcm.push_back ((int16_t) juce::jlimit (-32768, 32767, (int) std::lround ((a + (b - a) * fr) * 32767.0f)));
                }
                resamplePos += resampleRatio;
            }
            const int drop = juce::jmax (0, (int) resamplePos - 1);
            pending.erase (pending.begin(), pending.begin() + (ptrdiff_t) drop * set.channels);
            resamplePos -= drop;
        }
        const int frames = (int) (pcm.size() / 2);
        if (frames == 0) return true;
        const DWORD size = (DWORD) (frames * 4);
        IMFMediaBuffer* buf = nullptr;
        if (FAILED (MFCreateMemoryBuffer (size, &buf))) return false;
        BYTE* dst = nullptr; buf->Lock (&dst, nullptr, nullptr);
        std::memcpy (dst, pcm.data(), size);
        buf->Unlock(); buf->SetCurrentLength (size);
        IMFSample* smp = nullptr; MFCreateSample (&smp);
        smp->AddBuffer (buf);
        smp->SetSampleTime ((LONGLONG) std::llround (audioFrames * 1.0e7 / outRate));
        smp->SetSampleDuration ((LONGLONG) std::llround (frames * 1.0e7 / outRate));
        audioFrames += frames;
        const HRESULT hr = writer->WriteSample (aStream, smp);
        safeRelease (smp); safeRelease (buf);
        return SUCCEEDED (hr);
    }

    bool finish (juce::String& error) override
    {
        if (writer == nullptr) return false;
        const HRESULT hr = writer->Finalize();
        safeRelease (writer);
        if (FAILED (hr)) { error = "Couldn't finish the video (" + hrText (hr) + ")"; return false; }
        return true;
    }
    ~MFEncoder() override { safeRelease (writer); }

    MFScope mf;
    EncoderSettings set;
    IMFSinkWriter* writer = nullptr;
    DWORD vStream = 0, aStream = 0;
    long long frameIndex = 0, audioFrames = 0;
    UINT32 outRate = 48000; double resampleRatio = 1.0, resamplePos = 0;
    std::vector<float> pending;
};

class MFDecoder : public VideoDecoder
{
public:
    bool open (const juce::File& f, VideoInfo& info, juce::String& error) override
    {
        if (! mf.started) { error = "Media Foundation is not available on this PC"; return false; }
        file = f;
        if (! makeReader (error)) return false;
        IMFMediaType* cur = nullptr;
        reader->GetCurrentMediaType ((DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur);
        UINT32 w = 0, h = 0; MFGetAttributeSize (cur, MF_MT_FRAME_SIZE, &w, &h);
        UINT32 num = 30, den = 1; MFGetAttributeRatio (cur, MF_MT_FRAME_RATE, &num, &den);
        LONG stride = (LONG) w * 4;
        UINT32 st = 0; if (SUCCEEDED (cur->GetUINT32 (MF_MT_DEFAULT_STRIDE, &st))) stride = (LONG) (INT32) st;
        safeRelease (cur);
        PROPVARIANT var; PropVariantInit (&var);
        if (SUCCEEDED (reader->GetPresentationAttribute ((DWORD) MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &var)))
            info.duration = (double) var.uhVal.QuadPart / 1.0e7;
        PropVariantClear (&var);
        IMFMediaType* nat = nullptr;
        if (SUCCEEDED (reader->GetNativeMediaType ((DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &nat)))
        { UINT32 rot = 0; if (SUCCEEDED (nat->GetUINT32 (MF_MT_VIDEO_ROTATION, &rot))) info.rotation = (int) rot; safeRelease (nat); }
        IMFMediaType* at = nullptr;
        info.hasAudio = SUCCEEDED (reader->GetNativeMediaType ((DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, &at));
        safeRelease (at);
        decW = (int) w; decH = (int) h;                       // as decoded
        if (info.rotation == 90 || info.rotation == 270) std::swap (w, h);   // as shown
        info.width = (int) w; info.height = (int) h; info.fps = den ? (double) num / den : 30.0;
        vi = info; strideBytes = stride;
        return w > 0 && h > 0;
    }

    bool makeReader (juce::String& error)
    {
        safeRelease (reader);
        IMFAttributes* attr = nullptr; MFCreateAttributes (&attr, 1);
        attr->SetUINT32 (MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
        HRESULT hr = MFCreateSourceReaderFromURL (file.getFullPathName().toWideCharPointer(), attr, &reader);
        safeRelease (attr);
        if (FAILED (hr)) { error = "Can't open " + file.getFileName() + " (" + hrText (hr) + ")"; return false; }
        reader->SetStreamSelection ((DWORD) MF_SOURCE_READER_ALL_STREAMS, FALSE);
        reader->SetStreamSelection ((DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
        IMFMediaType* t = nullptr; MFCreateMediaType (&t);
        t->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Video);
        t->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_RGB32);
        hr = reader->SetCurrentMediaType ((DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, t);
        safeRelease (t);
        if (FAILED (hr)) { error = "Can't decode this video (" + hrText (hr) + ")"; return false; }
        haveCur = haveNext = eos = false; return true;
    }

    // keeps the frame on screen (cur) and the one after it (next); reads forward until next is in the future
    bool frameAt (double seconds, juce::Image& out) override
    {
        if (reader == nullptr) return false;
        const LONGLONG want = (LONGLONG) (seconds * 1.0e7);
        if (! haveCur || want < curTs - 10000 || want > curTs + (LONGLONG) 2.0e7)
        {
            // a VT_I8 position in 100 ns units (what SetCurrentPosition expects for GUID_NULL)
            PROPVARIANT var; PropVariantInit (&var);
            var.vt = VT_I8; var.hVal.QuadPart = want;
            reader->SetCurrentPosition (GUID_NULL, var);
            PropVariantClear (&var);
            haveNext = false; eos = false; haveCur = false;   // start clean from the keyframe the reader lands on
        }
        while (true)
        {
            if (haveNext)
            {
                if (nextTs <= want || ! haveCur) { std::swap (cur, next); curTs = nextTs; haveCur = true; haveNext = false; continue; }
                break;
            }
            if (eos) break;
            DWORD flags = 0; LONGLONG ts = 0; IMFSample* smp = nullptr;
            if (FAILED (reader->ReadSample ((DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr, &flags, &ts, &smp)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM))
            { safeRelease (smp); eos = true; continue; }
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) refreshType();
            if (smp == nullptr) continue;
            copySample (smp, next); safeRelease (smp);
            nextTs = ts; haveNext = true;
        }
        // hand out a copy: cur and next are reused for the frames that follow
        if (haveCur) out = (vi.rotation % 360 == 0) ? cur.createCopy() : rotateUpright (cur, vi.rotation);
        return haveCur;
    }

    // the decoder's real row pitch is often wider than the picture (rows padded to 16/64 pixels):
    // ask the buffer for it (IMF2DBuffer), else work it out from the buffer length
    void copySample (IMFSample* s, juce::Image& img)
    {
        if (! img.isValid() || img.getWidth() != decW || img.getHeight() != decH) img = juce::Image (juce::Image::ARGB, decW, decH, false);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        auto copyRows = [&] (const BYTE* first, LONG pitch)
        {
            for (int y = 0; y < decH; ++y)
            {
                const BYTE* row = first + (ptrdiff_t) y * pitch;
                auto* d = bd.getLinePointer (y);
                for (int x = 0; x < decW; ++x) { d[x * 4] = row[x * 4]; d[x * 4 + 1] = row[x * 4 + 1]; d[x * 4 + 2] = row[x * 4 + 2]; d[x * 4 + 3] = 255; }
            }
        };
        IMFMediaBuffer* b = nullptr;
        if (FAILED (s->GetBufferByIndex (0, &b)) && FAILED (s->ConvertToContiguousBuffer (&b))) return;
        IMF2DBuffer* b2 = nullptr;
        if (SUCCEEDED (b->QueryInterface (IID_PPV_ARGS (&b2))))
        {
            BYTE* scan0 = nullptr; LONG pitch = 0;
            if (SUCCEEDED (b2->Lock2D (&scan0, &pitch)))
            {
                if (std::abs (pitch) >= decW * 4) copyRows (scan0, pitch);   // scan0 is the top row either way
                b2->Unlock2D();
            }
            safeRelease (b2); safeRelease (b);
            return;
        }
        BYTE* src = nullptr; DWORD len = 0;
        if (SUCCEEDED (b->Lock (&src, nullptr, &len)))
        {
            LONG stride = strideBytes != 0 ? strideBytes : (LONG) decW * 4;
            const LONG inferred = decH > 0 ? (LONG) (len / (DWORD) decH) : 0;
            if ((DWORD) std::abs (stride) * (DWORD) decH > len || (inferred > std::abs (stride) && inferred % 4 == 0 && inferred < decW * 8))
                stride = stride < 0 ? -inferred : inferred;
            if (std::abs (stride) >= decW * 4 && (DWORD) std::abs (stride) * (DWORD) decH <= len)
                copyRows (stride > 0 ? src : src + (ptrdiff_t) (decH - 1) * (-stride), stride);
            b->Unlock();
        }
        safeRelease (b);
    }

    void refreshType()
    {
        IMFMediaType* cur = nullptr;
        if (FAILED (reader->GetCurrentMediaType ((DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur))) return;
        UINT32 w = 0, h = 0;
        if (SUCCEEDED (MFGetAttributeSize (cur, MF_MT_FRAME_SIZE, &w, &h)) && w > 0 && h > 0) { decW = (int) w; decH = (int) h; }
        UINT32 st = 0; strideBytes = SUCCEEDED (cur->GetUINT32 (MF_MT_DEFAULT_STRIDE, &st)) ? (LONG) (INT32) st : 0;
        safeRelease (cur);
    }

    bool readAudio (double sampleRate, juce::AudioBuffer<float>& out) override
    {
        IMFSourceReader* ar = nullptr;
        if (FAILED (MFCreateSourceReaderFromURL (file.getFullPathName().toWideCharPointer(), nullptr, &ar))) return false;
        ar->SetStreamSelection ((DWORD) MF_SOURCE_READER_ALL_STREAMS, FALSE);
        if (FAILED (ar->SetStreamSelection ((DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE))) { safeRelease (ar); return false; }
        IMFMediaType* t = nullptr; MFCreateMediaType (&t);
        t->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        t->SetGUID (MF_MT_SUBTYPE, MFAudioFormat_Float);
        HRESULT hr = ar->SetCurrentMediaType ((DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, t);
        safeRelease (t);
        if (FAILED (hr)) { safeRelease (ar); return false; }
        IMFMediaType* cur = nullptr; ar->GetCurrentMediaType ((DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM, &cur);
        UINT32 ch = 2, sr = 48000; cur->GetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, &ch); cur->GetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, &sr);
        safeRelease (cur);
        std::vector<float> data;
        while (true)
        {
            DWORD flags = 0; IMFSample* smp = nullptr;
            if (FAILED (ar->ReadSample ((DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, &smp)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) { safeRelease (smp); break; }
            if (smp == nullptr) continue;
            IMFMediaBuffer* b = nullptr; smp->ConvertToContiguousBuffer (&b);
            BYTE* p = nullptr; DWORD len = 0; b->Lock (&p, nullptr, &len);
            data.insert (data.end(), (const float*) p, (const float*) p + len / sizeof (float));
            b->Unlock(); safeRelease (b); safeRelease (smp);
        }
        safeRelease (ar);
        const int srcFrames = (int) (data.size() / juce::jmax (1u, ch));
        if (srcFrames == 0) return false;
        const double ratio = (double) sr / sampleRate;
        const int frames = (int) (srcFrames / ratio);
        out.setSize (2, frames);
        for (int i = 0; i < frames; ++i)
        {
            const double pos = i * ratio; const int i0 = juce::jmin (srcFrames - 1, (int) pos), i1 = juce::jmin (srcFrames - 1, i0 + 1);
            const float fr = (float) (pos - i0);
            for (int c = 0; c < 2; ++c)
            {
                const int sc = juce::jmin ((int) ch - 1, c);
                const float a = data[(size_t) i0 * ch + (size_t) sc], b = data[(size_t) i1 * ch + (size_t) sc];
                out.setSample (c, i, a + (b - a) * fr);
            }
        }
        return true;
    }

    ~MFDecoder() override { safeRelease (reader); }
    MFScope mf;
    juce::File file; VideoInfo vi;
    IMFSourceReader* reader = nullptr;
    LONG strideBytes = 0; int decW = 0, decH = 0;
    LONGLONG curTs = 0, nextTs = 0;
    bool haveCur = false, haveNext = false, eos = false;
    juce::Image cur, next;
};

std::unique_ptr<VideoEncoder> VideoEncoder::create() { return std::make_unique<MFEncoder>(); }
std::unique_ptr<VideoDecoder> VideoDecoder::create() { return std::make_unique<MFDecoder>(); }
} // namespace cntnt
#endif
