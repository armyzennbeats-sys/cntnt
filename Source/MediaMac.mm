// macOS: AVFoundation. AVAssetWriter (H.264 + AAC) for export, AVAssetReader for import. Built with ARC.
#include <juce_audio_basics/juce_audio_basics.h>
#include "Media.h"
#if JUCE_MAC
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

namespace cntnt
{
class AVEncoder : public VideoEncoder
{
public:
    bool open (const juce::File& f, const EncoderSettings& s, juce::String& error) override
    {
        set = s;
        f.deleteFile();
        NSURL* url = [NSURL fileURLWithPath: [NSString stringWithUTF8String: f.getFullPathName().toRawUTF8()]];
        NSError* err = nil;
        writer = [[AVAssetWriter alloc] initWithURL: url fileType: AVFileTypeMPEG4 error: &err];
        if (writer == nil) { error = "Can't create the video file"; return false; }
        writer.shouldOptimizeForNetworkUse = YES;   // moov at the front: plays while it downloads to a phone

        NSDictionary* comp = @{ AVVideoAverageBitRateKey: @(s.videoKbps * 1000),
                                AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel,
                                AVVideoMaxKeyFrameIntervalKey: @(s.fps * 2),
                                AVVideoExpectedSourceFrameRateKey: @(s.fps) };
        NSDictionary* vset = @{ AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @(s.width), AVVideoHeightKey: @(s.height),
                                AVVideoCompressionPropertiesKey: comp };
        vIn = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeVideo outputSettings: vset];
        vIn.expectsMediaDataInRealTime = NO;
        NSDictionary* pbAttrs = @{ (NSString*) kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
                                   (NSString*) kCVPixelBufferWidthKey: @(s.width), (NSString*) kCVPixelBufferHeightKey: @(s.height) };
        adaptor = [AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput: vIn sourcePixelBufferAttributes: pbAttrs];
        if (! [writer canAddInput: vIn]) { error = "H.264 isn't available"; return false; }
        [writer addInput: vIn];

        if (s.hasAudio)
        {
            AudioChannelLayout layout = {}; layout.mChannelLayoutTag = kAudioChannelLayoutTag_Stereo;
            NSDictionary* aset = @{ AVFormatIDKey: @(kAudioFormatMPEG4AAC), AVSampleRateKey: @(s.sampleRate >= 47000 ? 48000 : 44100),
                                    AVNumberOfChannelsKey: @2, AVEncoderBitRateKey: @(juce::jmin (320, s.audioKbps) * 1000),
                                    AVChannelLayoutKey: [NSData dataWithBytes: &layout length: sizeof (layout)] };
            aIn = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeAudio outputSettings: aset];
            aIn.expectsMediaDataInRealTime = NO;
            if (! [writer canAddInput: aIn]) { error = "AAC isn't available"; return false; }
            [writer addInput: aIn];
            AudioStreamBasicDescription asbd = {};
            asbd.mSampleRate = s.sampleRate; asbd.mFormatID = kAudioFormatLinearPCM;
            asbd.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
            asbd.mChannelsPerFrame = 2; asbd.mBitsPerChannel = 32; asbd.mFramesPerPacket = 1;
            asbd.mBytesPerFrame = 8; asbd.mBytesPerPacket = 8;
            CMAudioFormatDescriptionCreate (kCFAllocatorDefault, &asbd, 0, nullptr, 0, nullptr, nullptr, &audioFmt);
        }
        if (! [writer startWriting]) { error = "Can't start writing the video"; return false; }
        [writer startSessionAtSourceTime: kCMTimeZero];
        return true;
    }

    bool waitFor (AVAssetWriterInput* in)
    {
        for (int i = 0; i < 4000 && ! in.readyForMoreMediaData; ++i)
        {
            if (writer.status == AVAssetWriterStatusFailed) return false;
            juce::Thread::sleep (1);
        }
        return in.readyForMoreMediaData;
    }

    bool addFrame (const juce::uint8* bgra) override { return addFrameAt (bgra, (double) frameIndex / set.fps); }
    bool addFrameAt (const juce::uint8* bgra, double seconds) override
    {
        if (! waitFor (vIn)) return false;
        CVPixelBufferRef pb = nullptr;
        if (adaptor.pixelBufferPool == nil || CVPixelBufferPoolCreatePixelBuffer (nullptr, adaptor.pixelBufferPool, &pb) != kCVReturnSuccess)
            CVPixelBufferCreate (kCFAllocatorDefault, (size_t) set.width, (size_t) set.height, kCVPixelFormatType_32BGRA, nullptr, &pb);
        if (pb == nullptr) return false;
        CVPixelBufferLockBaseAddress (pb, 0);
        auto* dst = (juce::uint8*) CVPixelBufferGetBaseAddress (pb);
        const size_t stride = CVPixelBufferGetBytesPerRow (pb);
        for (int y = 0; y < set.height; ++y) std::memcpy (dst + (size_t) y * stride, bgra + (size_t) y * (size_t) set.width * 4, (size_t) set.width * 4);
        CVPixelBufferUnlockBaseAddress (pb, 0);
        const BOOL ok = [adaptor appendPixelBuffer: pb withPresentationTime: CMTimeMakeWithSeconds (seconds, 60000)];
        CVPixelBufferRelease (pb);
        ++frameIndex;
        return ok;
    }

    bool addAudio (const float* x, int n) override
    {
        if (! set.hasAudio || n <= 0) return true;
        if (! waitFor (aIn)) return false;
        std::vector<float> st ((size_t) n * 2);
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 2; ++c) st[(size_t) i * 2 + (size_t) c] = x[i * set.channels + juce::jmin (c, set.channels - 1)];
        CMBlockBufferRef block = nullptr;
        const size_t bytes = st.size() * sizeof (float);
        if (CMBlockBufferCreateWithMemoryBlock (kCFAllocatorDefault, nullptr, bytes, kCFAllocatorDefault, nullptr, 0, bytes, kCMBlockBufferAssureMemoryNowFlag, &block) != noErr) return false;
        CMBlockBufferReplaceDataBytes (st.data(), block, 0, bytes);
        CMSampleBufferRef sb = nullptr;
        CMAudioSampleBufferCreateReadyWithPacketDescriptions (kCFAllocatorDefault, block, audioFmt, (CMItemCount) n,
                                                             CMTimeMake (audioFrames, (int32_t) set.sampleRate), nullptr, &sb);
        CFRelease (block);
        if (sb == nullptr) return false;
        const BOOL ok = [aIn appendSampleBuffer: sb];
        CFRelease (sb);
        audioFrames += n;
        return ok;
    }

    bool finish (juce::String& error) override
    {
        [vIn markAsFinished];
        if (aIn != nil) [aIn markAsFinished];
        __block bool done = false;
        [writer finishWritingWithCompletionHandler: ^{ done = true; }];
        for (int i = 0; i < 60000 && ! done; ++i) juce::Thread::sleep (2);
        if (writer.status != AVAssetWriterStatusCompleted) { error = "Couldn't finish the video"; return false; }
        return true;
    }
    ~AVEncoder() override { if (audioFmt) CFRelease (audioFmt); }

    EncoderSettings set;
    AVAssetWriter* writer = nil;
    AVAssetWriterInput* vIn = nil; AVAssetWriterInput* aIn = nil;
    AVAssetWriterInputPixelBufferAdaptor* adaptor = nil;
    CMAudioFormatDescriptionRef audioFmt = nullptr;
    long long frameIndex = 0; int64_t audioFrames = 0;
};

class AVDecoder : public VideoDecoder
{
public:
    bool open (const juce::File& f, VideoInfo& info, juce::String& error) override
    {
        NSURL* url = [NSURL fileURLWithPath: [NSString stringWithUTF8String: f.getFullPathName().toRawUTF8()]];
        asset = [AVURLAsset URLAssetWithURL: url options: @{ AVURLAssetPreferPreciseDurationAndTimingKey: @YES }];
        NSArray* vt = [asset tracksWithMediaType: AVMediaTypeVideo];
        if (vt.count == 0) { error = "No video in " + f.getFileName(); return false; }
        vtrack = vt[0];
        CGSize sz = CGSizeApplyAffineTransform (vtrack.naturalSize, vtrack.preferredTransform);
        info.width = (int) std::abs (sz.width); info.height = (int) std::abs (sz.height);
        info.fps = vtrack.nominalFrameRate > 0 ? vtrack.nominalFrameRate : 30.0;
        info.duration = CMTimeGetSeconds (asset.duration);
        const CGAffineTransform t = vtrack.preferredTransform;
        info.rotation = (int) std::lround (std::atan2 (t.b, t.a) * 180.0 / juce::MathConstants<double>::pi);
        info.hasAudio = [asset tracksWithMediaType: AVMediaTypeAudio].count > 0;
        vi = info;
        return info.width > 0;
    }

    bool startAt (double t)
    {
        reader = nil; output = nil; haveNext = false;
        NSError* err = nil;
        reader = [[AVAssetReader alloc] initWithAsset: asset error: &err];
        if (reader == nil) return false;
        output = [[AVAssetReaderTrackOutput alloc] initWithTrack: vtrack outputSettings: @{ (NSString*) kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
        output.alwaysCopiesSampleData = NO;
        [reader addOutput: output];
        reader.timeRange = CMTimeRangeMake (CMTimeMakeWithSeconds (juce::jmax (0.0, t - 0.05), 60000), kCMTimePositiveInfinity);
        return [reader startReading];
    }

    bool readNext()
    {
        if (reader == nil || reader.status != AVAssetReaderStatusReading) return false;
        CMSampleBufferRef sb = [output copyNextSampleBuffer];
        if (sb == nullptr) return false;
        nextTs = CMTimeGetSeconds (CMSampleBufferGetPresentationTimeStamp (sb));
        CVImageBufferRef ib = CMSampleBufferGetImageBuffer (sb);
        if (ib != nullptr)
        {
            CVPixelBufferLockBaseAddress (ib, kCVPixelBufferLock_ReadOnly);
            const int w = (int) CVPixelBufferGetWidth (ib), h = (int) CVPixelBufferGetHeight (ib);
            const size_t stride = CVPixelBufferGetBytesPerRow (ib);
            auto* src = (const juce::uint8*) CVPixelBufferGetBaseAddress (ib);
            if (! next.isValid() || next.getWidth() != w || next.getHeight() != h) next = juce::Image (juce::Image::ARGB, w, h, false);
            {
                juce::Image::BitmapData bd (next, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < h; ++y)
                {
                    auto* d = bd.getLinePointer (y); const auto* s = src + (size_t) y * stride;
                    for (int x = 0; x < w; ++x) { d[x * 4] = s[x * 4]; d[x * 4 + 1] = s[x * 4 + 1]; d[x * 4 + 2] = s[x * 4 + 2]; d[x * 4 + 3] = 255; }
                }
            }
            CVPixelBufferUnlockBaseAddress (ib, kCVPixelBufferLock_ReadOnly);
        }
        CFRelease (sb);
        haveNext = true;
        return true;
    }

    bool frameAt (double t, juce::Image& out) override
    {
        if (! haveCur || t < curTs - 0.001 || t > curTs + 2.0) { if (! startAt (t)) return false; haveCur = false; }
        while (true)
        {
            if (haveNext)
            {
                if (nextTs <= t + 1e-4 || ! haveCur) { std::swap (cur, next); curTs = nextTs; haveCur = true; haveNext = false; continue; }
                break;
            }
            if (! readNext()) break;
        }
        // hand out a copy: cur and next are reused for the frames that follow
        if (haveCur) out = (vi.rotation % 360 == 0) ? cur.createCopy() : rotateUpright (cur, vi.rotation);
        return haveCur;
    }

    bool readAudio (double sampleRate, juce::AudioBuffer<float>& out) override
    {
        NSArray* at = [asset tracksWithMediaType: AVMediaTypeAudio];
        if (at.count == 0) return false;
        NSError* err = nil;
        AVAssetReader* r = [[AVAssetReader alloc] initWithAsset: asset error: &err];
        NSDictionary* settings = @{ AVFormatIDKey: @(kAudioFormatLinearPCM), AVSampleRateKey: @(sampleRate), AVNumberOfChannelsKey: @2,
                                    AVLinearPCMBitDepthKey: @32, AVLinearPCMIsFloatKey: @YES, AVLinearPCMIsNonInterleaved: @NO, AVLinearPCMIsBigEndianKey: @NO };
        AVAssetReaderTrackOutput* o = [[AVAssetReaderTrackOutput alloc] initWithTrack: at[0] outputSettings: settings];
        [r addOutput: o];
        if (! [r startReading]) return false;
        std::vector<float> data;
        while (CMSampleBufferRef sb = [o copyNextSampleBuffer])
        {
            CMBlockBufferRef bb = CMSampleBufferGetDataBuffer (sb);
            const size_t len = CMBlockBufferGetDataLength (bb);
            const size_t old = data.size(); data.resize (old + len / sizeof (float));
            CMBlockBufferCopyDataBytes (bb, 0, len, data.data() + old);
            CFRelease (sb);
        }
        const int frames = (int) (data.size() / 2);
        out.setSize (2, frames);
        for (int i = 0; i < frames; ++i) { out.setSample (0, i, data[(size_t) i * 2]); out.setSample (1, i, data[(size_t) i * 2 + 1]); }
        return frames > 0;
    }

    AVURLAsset* asset = nil; AVAssetTrack* vtrack = nil;
    AVAssetReader* reader = nil; AVAssetReaderTrackOutput* output = nil;
    VideoInfo vi;
    juce::Image cur, next; double curTs = 0, nextTs = 0; bool haveCur = false, haveNext = false;
};

std::unique_ptr<VideoEncoder> VideoEncoder::create() { return std::make_unique<AVEncoder>(); }
std::unique_ptr<VideoDecoder> VideoDecoder::create() { return std::make_unique<AVDecoder>(); }
} // namespace cntnt
#endif
