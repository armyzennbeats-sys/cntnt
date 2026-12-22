// Linux (development and tests): talks to the ffmpeg program through pipes.
#include <juce_audio_basics/juce_audio_basics.h>
#include "Media.h"
#if JUCE_LINUX
#include <cstdio>

namespace cntnt
{
class FFmpegEncoder : public VideoEncoder
{
public:
    bool open (const juce::File& f, const EncoderSettings& s, juce::String& error) override
    {
        set = s; file = f;
        tmpAudio = f.getSiblingFile (f.getFileNameWithoutExtension() + ".audio.raw");
        tmpVideo = f.getSiblingFile (f.getFileNameWithoutExtension() + ".video.mp4");
        juce::String cmd = "ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgra -s " + juce::String (s.width) + "x" + juce::String (s.height)
                         + " -r " + juce::String (s.fps) + " -i - -c:v libx264 -preset veryfast -b:v " + juce::String (s.videoKbps) + "k -pix_fmt yuv420p "
                         + tmpVideo.getFullPathName().quoted();
        pipe = popen (cmd.toRawUTF8(), "w");
        if (pipe == nullptr) { error = "ffmpeg not found"; return false; }
        audioOut = std::make_unique<juce::FileOutputStream> (tmpAudio);
        audioOut->setPosition (0); audioOut->truncate();
        return true;
    }
    bool addFrame (const juce::uint8* bgra) override
    {
        return fwrite (bgra, 1, (size_t) set.width * (size_t) set.height * 4, pipe) == (size_t) set.width * (size_t) set.height * 4;
    }
    bool addAudio (const float* x, int n) override { return audioOut->write (x, (size_t) n * (size_t) set.channels * sizeof (float)); }
    bool finish (juce::String& error) override
    {
        if (pipe) { pclose (pipe); pipe = nullptr; }
        audioOut.reset();
        juce::String cmd = "ffmpeg -y -loglevel error -i " + tmpVideo.getFullPathName().quoted();
        if (set.hasAudio)
            cmd += " -f f32le -ar " + juce::String ((int) set.sampleRate) + " -ac " + juce::String (set.channels) + " -i " + tmpAudio.getFullPathName().quoted()
                 + " -c:a aac -b:a " + juce::String (set.audioKbps) + "k";
        cmd += " -c:v copy -movflags +faststart -shortest " + file.getFullPathName().quoted();
        const int rc = system (cmd.toRawUTF8());
        tmpAudio.deleteFile(); tmpVideo.deleteFile();
        if (rc != 0) { error = "ffmpeg mux failed"; return false; }
        return true;
    }
    ~FFmpegEncoder() override { if (pipe) pclose (pipe); }
    EncoderSettings set; juce::File file, tmpAudio, tmpVideo; FILE* pipe = nullptr;
    std::unique_ptr<juce::FileOutputStream> audioOut;
};

class FFmpegDecoder : public VideoDecoder
{
public:
    bool open (const juce::File& f, VideoInfo& info, juce::String& error) override
    {
        file = f;
        juce::ChildProcess p;
        // argument list, not one string: ChildProcess passes quotes through literally
        if (! p.start (juce::StringArray { "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height,r_frame_rate:format=duration", "-of", "default=nw=1", f.getFullPathName() }))
        { error = "ffprobe not found"; return false; }
        auto out = p.readAllProcessOutput();
        for (auto line : juce::StringArray::fromLines (out))
        {
            if (line.startsWith ("width=")) info.width = line.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            if (line.startsWith ("height=")) info.height = line.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            if (line.startsWith ("duration=")) info.duration = line.fromFirstOccurrenceOf ("=", false, false).getDoubleValue();
            if (line.startsWith ("r_frame_rate=")) { auto r = line.fromFirstOccurrenceOf ("=", false, false); info.fps = r.upToFirstOccurrenceOf ("/", false, false).getDoubleValue() / juce::jmax (1.0, r.fromFirstOccurrenceOf ("/", false, false).getDoubleValue()); }
        }
        juce::ChildProcess a;
        a.start (juce::StringArray { "ffprobe", "-v", "error", "-select_streams", "a", "-show_entries", "stream=index", "-of", "csv=p=0", f.getFullPathName() });
        info.hasAudio = a.readAllProcessOutput().trim().isNotEmpty();
        vi = info;
        return info.width > 0 && info.height > 0;
    }
    bool frameAt (double t, juce::Image& out) override
    {
        const int idx = (int) std::floor (t * vi.fps + 1e-6);
        if (pipe == nullptr || idx < nextIdx || idx > nextIdx + (int) (vi.fps * 2))
        {
            if (pipe) pclose (pipe);
            const double start = idx / vi.fps;
            juce::String cmd = "ffmpeg -loglevel error -ss " + juce::String (start, 4) + " -i " + file.getFullPathName().quoted()
                             + " -f rawvideo -pix_fmt bgra -r " + juce::String (vi.fps, 4) + " -";
            pipe = popen (cmd.toRawUTF8(), "r");
            nextIdx = idx;
        }
        const size_t sz = (size_t) vi.width * (size_t) vi.height * 4;
        buf.resize (sz);
        while (nextIdx <= idx)
        {
            if (fread (buf.data(), 1, sz, pipe) != sz) return have;
            ++nextIdx; have = true;
        }
        if (! out.isValid() || out.getWidth() != vi.width || out.getHeight() != vi.height) out = juce::Image (juce::Image::ARGB, vi.width, vi.height, false);
        juce::Image::BitmapData bd (out, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < vi.height; ++y) std::memcpy (bd.getLinePointer (y), buf.data() + (size_t) y * (size_t) vi.width * 4, (size_t) vi.width * 4);
        return true;
    }
    bool readAudio (double sr, juce::AudioBuffer<float>& out) override
    {
        if (! vi.hasAudio) return false;
        juce::String cmd = "ffmpeg -loglevel error -i " + file.getFullPathName().quoted() + " -f f32le -ac 2 -ar " + juce::String ((int) sr) + " -";
        FILE* p = popen (cmd.toRawUTF8(), "r");
        std::vector<float> data; float tmp[4096];
        size_t n;
        while ((n = fread (tmp, sizeof (float), 4096, p)) > 0) data.insert (data.end(), tmp, tmp + n);
        pclose (p);
        const int frames = (int) (data.size() / 2);
        out.setSize (2, frames);
        for (int i = 0; i < frames; ++i) { out.setSample (0, i, data[(size_t) i * 2]); out.setSample (1, i, data[(size_t) i * 2 + 1]); }
        return frames > 0;
    }
    ~FFmpegDecoder() override { if (pipe) pclose (pipe); }
    juce::File file; VideoInfo vi; FILE* pipe = nullptr; int nextIdx = 0; bool have = false; std::vector<juce::uint8> buf;
};

std::unique_ptr<VideoEncoder> VideoEncoder::create() { return std::make_unique<FFmpegEncoder>(); }
std::unique_ptr<VideoDecoder> VideoDecoder::create() { return std::make_unique<FFmpegDecoder>(); }
} // namespace cntnt
#endif
