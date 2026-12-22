#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"
#include "Clip.h"
#include "Platforms.h"
#include "ShareServer.h"

class CntntProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    CntntProcessor();
    ~CntntProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CNTNT"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---------------------------------------------------------------- live analysis (audio thread -> GL thread)
    struct LiveSnapshot { cntnt::Features features; std::array<float, 2048> wave {}; double hostBpm = 0; bool hostPlaying = false; };
    LiveSnapshot getLive();
    std::atomic<float> inputMeter { 0 };

    // ---------------------------------------------------------------- the clip
    std::shared_ptr<cntnt::Clip> getClip() { return std::atomic_load (&clip); }
    void setClip (std::shared_ptr<cntnt::Clip> c);
    void loadAudioFile (const juce::File& f);          // async
    std::atomic<int> clipLoads { 0 };                  // loads in flight
    std::atomic<double> clipIn { 0 }, clipOut { 15 };   // seconds
    std::atomic<double> playhead { 0 };                 // seconds into the clip
    std::atomic<bool> clipPlaying { false }, loopClip { true }, monitorClip { true };
    juce::String status; std::atomic<int> statusSerial { 0 };
    void setStatus (const juce::String& s) { status = s; ++statusSerial; }

    // REC: capture what plays through CNTNT in the DAW
    void armCapture (bool on);
    std::atomic<bool> captureArmed { false }, capturing { false };
    double captureSeconds() const { return (double) captureLen.load() / juce::jmax (1.0, captureRate); }

    // ---------------------------------------------------------------- media the visuals use
    juce::File imageFile, videoFile, fontFile, takeFile;
    juce::Image userImage; std::atomic<int> imageSerial { 0 };
    void setUserImage (const juce::File& f);
    cntnt::TextContent text; juce::CriticalSection textLock;
    cntnt::TextContent getText() { const juce::ScopedLock l (textLock); return text; }
    void setFontFile (const juce::File& f);
    std::vector<cntnt::GridTile> tiles;
    int platform = 0; int exportFps = 30;
    juce::File exportFolder;
    double takeClipStart = 0;                 // where in the clip the camera take began

    // "Send to phone" stays up while CNTNT is loaded, even with the window closed
    cntnt::ShareServer share;

    // PERFORM: a setlist of songs, each with a look (factory preset index, or a user preset file)
    struct SetItem { juce::File song; int factory = 0; juce::File userPreset; };
    std::vector<SetItem> setlist; int setIndex = -1;
    void goToSetItem (int i);

    static juce::File appFolder (const juce::String& sub);   // Documents/CNTNT/<sub>
    static bool isStandalone() { return juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_Standalone; }

    // user presets
    juce::File userPresetFolder() const { return appFolder ("Presets"); }
    void saveUserPreset (const juce::String& name);
    bool loadPresetFile (const juce::File& f);
    void applyFactory (int index);
    std::atomic<int> presetSerial { 0 };

private:
    void timerCallback() override;
    void finishCapture();

    double sr = 48000;
    cntnt::Analyzer analyzer;
    juce::SpinLock liveLock;
    LiveSnapshot live;
    std::array<float, 2048> waveRing {}; int waveW = 0;
    std::vector<float> mono;

    std::shared_ptr<cntnt::Clip> clip;
    double clipPos = 0;                     // samples into the clip (audio thread)

    // capture buffer (16-bit, allocated when armed)
    std::vector<juce::int16> capture; std::atomic<juce::int64> captureLen { 0 };
    double captureRate = 48000, captureStartPpq = -1, captureBpm = 0;
    bool wasPlaying = false;
    juce::ThreadPool pool { 2 };
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CntntProcessor)
};
