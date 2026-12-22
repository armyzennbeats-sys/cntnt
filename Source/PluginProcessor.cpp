#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;
using namespace cntnt;

CntntProcessor::CntntProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CNTNT", createLayout())
{
    analyzer.prepare (48000);
    for (int i = 0; i < 36; ++i) tiles.push_back ({ i % NumRooms, (i / NumRooms) * 3 % 8, i % 7, (i + 2) % 7 });
    exportFolder = appFolder ("Exports");
    startTimerHz (10);
}

CntntProcessor::~CntntProcessor() { stopTimer(); share.stop(); pool.removeAllJobs (true, 4000); }

File CntntProcessor::appFolder (const String& sub)
{
    auto f = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("CNTNT").getChildFile (sub);
    f.createDirectory();
    return f;
}

bool CntntProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == out || in.isDisabled();
}

void CntntProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    analyzer.prepare (sampleRate);
    mono.assign ((size_t) jmax (1, samplesPerBlock) * 2, 0.0f);
}

CntntProcessor::LiveSnapshot CntntProcessor::getLive()
{
    const SpinLock::ScopedLockType l (liveLock);
    return live;
}

void CntntProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();
    for (int c = nIn; c < nOut; ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    // host transport: tempo and beat position make the beat clock exact in a DAW
    double bpm = 0, ppq = 0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }

    // clip playback (preview) mixes the clip into the output
    auto c = std::atomic_load (&clip);
    const bool clipMode = pb (apvts, "source") && c != nullptr && c->ready.load();
    if (clipMode && clipPlaying.load())
    {
        const double ratio = c->sampleRate / sr;
        const double inS = clipIn.load() * c->sampleRate, outS = jmin ((double) c->audio.getNumSamples(), clipOut.load() * c->sampleRate);
        if (clipPos < inS || clipPos >= outS) clipPos = inS;
        const bool mon = monitorClip.load();
        for (int i = 0; i < n; ++i)
        {
            const int k = (int) clipPos;
            if (mon)
                for (int ch = 0; ch < jmin (2, nOut); ++ch)
                    buffer.addSample (ch, i, c->audio.getSample (jmin (ch, c->audio.getNumChannels() - 1), jmin (k, c->audio.getNumSamples() - 1)));
            clipPos += ratio;
            if (clipPos >= outS) { if (loopClip.load()) clipPos = inS; else { clipPlaying.store (false); break; } }
        }
        playhead.store (clipPos / c->sampleRate - clipIn.load());
    }

    // live analysis of what comes in
    if ((int) mono.size() < n) return;   // never allocate here
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        float s = 0; for (int ch = 0; ch < jmax (1, nIn); ++ch) s += buffer.getSample (jmin (ch, buffer.getNumChannels() - 1), i);
        mono[(size_t) i] = s / (float) jmax (1, nIn);
        peak = jmax (peak, std::abs (mono[(size_t) i]));
    }
    inputMeter.store (jmax (peak, inputMeter.load() * 0.9f));
    analyzer.setInputGainDb (pv (apvts, "input"));
    if (playing && bpm > 0) analyzer.setBeatClock (true, ppq, bpm); else analyzer.setBeatClock (false, 0, 120);
    Features latest; bool got = false;
    analyzer.push (mono.data(), n, [&] (const Features& f) { latest = f; got = true; });
    for (int i = 0; i < n; ++i)
    {
        waveRing[(size_t) waveW * 2] = buffer.getSample (0, i);
        waveRing[(size_t) waveW * 2 + 1] = buffer.getSample (jmin (1, buffer.getNumChannels() - 1), i);
        waveW = (waveW + 1) % 1024;
    }
    if (const SpinLock::ScopedTryLockType l (liveLock); l.isLocked())
    {
        if (got) live.features = latest;
        for (int i = 0; i < 1024; ++i)
        {
            const int k = (waveW + i) % 1024;
            live.wave[(size_t) i * 2] = waveRing[(size_t) k * 2]; live.wave[(size_t) i * 2 + 1] = waveRing[(size_t) k * 2 + 1];
        }
        live.hostBpm = bpm; live.hostPlaying = playing;
    }

    // REC: in a DAW record while the transport plays; standalone records straight away
    if (captureArmed.load() && ! capture.empty())
    {
        const bool roll = isStandalone() ? true : playing;
        if (roll)
        {
            if (! capturing.load()) { capturing.store (true); captureRate = sr; captureStartPpq = playing ? ppq : -1; captureBpm = bpm; }
            auto len = captureLen.load();
            const auto cap = (juce::int64) capture.size() / 2;
            for (int i = 0; i < n && len < cap; ++i, ++len)
                for (int ch = 0; ch < 2; ++ch)
                    capture[(size_t) len * 2 + (size_t) ch] = (int16) jlimit (-32768, 32767, (int) (buffer.getSample (jmin (ch, buffer.getNumChannels() - 1), i) * 32767.0f));
            captureLen.store (len);
            if (len >= cap) captureArmed.store (false);   // full: stops, the timer turns it into the clip
        }
        else if (capturing.load()) captureArmed.store (false);   // transport stopped: done
    }
    wasPlaying = playing;
}

void CntntProcessor::armCapture (bool on)
{
    if (on)
    {
        capture.assign ((size_t) (sr * 60 * 10) * 2, 0);   // up to 10 minutes
        captureLen.store (0); capturing.store (false);
        captureArmed.store (true);
        setStatus (isStandalone() ? "Recording..." : "REC armed: press play in your DAW");
    }
    else captureArmed.store (false);
}

void CntntProcessor::finishCapture()
{
    const auto len = captureLen.load();
    capturing.store (false);
    if (len < (juce::int64) (captureRate * 1.0)) { setStatus ("Recording too short"); capture.clear(); capture.shrink_to_fit(); return; }
    auto c = std::make_shared<Clip>();
    c->sampleRate = captureRate; c->name = "Capture " + Time::getCurrentTime().formatted ("%H:%M");
    c->audio.setSize (2, (int) len);
    for (int i = 0; i < (int) len; ++i)
        for (int ch = 0; ch < 2; ++ch) c->audio.setSample (ch, i, capture[(size_t) i * 2 + (size_t) ch] / 32767.0f);
    capture.clear(); capture.shrink_to_fit();
    // keep a copy on disk so the session can reload it
    auto f = appFolder ("Captures").getNonexistentChildFile ("capture " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".wav");
    {
        WavAudioFormat wf;
        std::unique_ptr<OutputStream> os = std::make_unique<FileOutputStream> (f);
        if (auto w = wf.createWriterFor (os, AudioFormatWriterOptions().withSampleRate (captureRate).withNumChannels (2).withBitsPerSample (24)))
            w->writeFromAudioSampleBuffer (c->audio, 0, c->audio.getNumSamples());
    }
    c->sourceFile = f;
    // tempo: from the DAW when it gave one; the first beat from where the capture started
    float bpmHint = (float) captureBpm; double firstBeat = -1;
    if (captureStartPpq >= 0 && captureBpm > 0)
    {
        const double frac = captureStartPpq - std::floor (captureStartPpq);
        firstBeat = frac > 1e-6 ? (1.0 - frac) * 60.0 / captureBpm : 0.0;
    }
    pool.addJob ([this, c, bpmHint, firstBeat]
    {
        c->analyse (bpmHint, firstBeat);
        MessageManager::callAsync ([this, c] { setClip (c); setStatus ("Captured " + String (c->length(), 1) + " s at " + String (roundToInt (c->bpm)) + " BPM"); });
    });
    setStatus ("Analysing the capture...");
}

void CntntProcessor::setClip (std::shared_ptr<Clip> c)
{
    std::atomic_store (&clip, c);
    clipPos = 0; playhead.store (0);
    if (c != nullptr)
    {
        // default section: the first 15 s (or the whole clip if shorter), on a bar line
        clipIn.store (0);
        clipOut.store (jmin (c->length(), 15.0));
        if (auto* p = apvts.getParameter ("source")) p->setValueNotifyingHost (1.0f);
    }
}

void CntntProcessor::loadAudioFile (const File& f)
{
    setStatus ("Loading " + f.getFileName() + "...");
    ++clipLoads;
    pool.addJob ([this, f]
    {
        String err;
        auto c = Clip::load (f, err);
        if (c == nullptr) { MessageManager::callAsync ([this, err] { --clipLoads; setStatus (err); }); return; }
        c->analyse();
        MessageManager::callAsync ([this, c] { --clipLoads; setClip (c); setStatus (c->name + ": " + String (c->length(), 1) + " s, " + String (roundToInt (c->bpm)) + " BPM"); });
    });
}

void CntntProcessor::setUserImage (const File& f)
{
    auto img = ImageFileFormat::loadFrom (f);
    if (! img.isValid()) { setStatus ("Can't read " + f.getFileName()); return; }
    // keep textures sane
    if (img.getWidth() > 2048 || img.getHeight() > 2048)
        img = img.rescaled (jmin (2048, img.getWidth() * 2048 / jmax (img.getWidth(), img.getHeight())),
                            jmin (2048, img.getHeight() * 2048 / jmax (img.getWidth(), img.getHeight())), Graphics::highResamplingQuality);
    imageFile = f; userImage = img; ++imageSerial;
}

void CntntProcessor::setFontFile (const File& f)
{
    MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return;
    auto tf = Typeface::createSystemTypefaceFor (mb.getData(), mb.getSize());
    if (tf == nullptr) { setStatus ("Can't use " + f.getFileName() + " as a font"); return; }
    const ScopedLock l (textLock);
    text.customFace = tf; text.fontName = {}; fontFile = f;
    setStatus ("Font: " + f.getFileNameWithoutExtension());
}

void CntntProcessor::timerCallback()
{
    if (! captureArmed.load() && capturing.load()) finishCapture();
}

// ---------------------------------------------------------------- presets
int CntntProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String CntntProcessor::getProgramName (int i) { return isPositiveAndBelow (i, getNumPrograms()) ? String (factoryPresets()[(size_t) i].name) : String ("Default"); }
void CntntProcessor::setCurrentProgram (int i) { if (isPositiveAndBelow (i, getNumPrograms())) applyFactory (i); }

static bool isFx (const String& id)
{
    return id.startsWith ("tex") || id.startsWith ("dit") || id.startsWith ("glass") || id.startsWith ("track") || id.startsWith ("chroma") || id == "strobe" || id == "invert";
}

void CntntProcessor::applyFactory (int index)
{
    currentPreset = index;
    const bool lock = pb (apvts, "fxLock");
    const StringArray keep { "source", "input", "line", "fxLock", "gridLink" };
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (keep.contains (id) || (lock && isFx (id))) continue;
            rp->setValueNotifyingHost (rp->getDefaultValue());
        }
    for (auto& kv : factoryPresets()[(size_t) index].values)
    {
        const String id (kv.first);
        if (lock && isFx (id)) continue;
        if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (kv.second));
    }
    ++presetSerial;
}

void CntntProcessor::saveUserPreset (const String& name)
{
    auto st = apvts.copyState();
    for (auto id : { "source", "input" }) st.removeChild (st.getChildWithProperty ("id", id), nullptr);
    if (auto xml = st.createXml())
    {
        xml->setAttribute ("presetName", name);
        xml->writeTo (userPresetFolder().getChildFile (File::createLegalFileName (name) + ".cntnt"));
    }
}

bool CntntProcessor::loadPresetFile (const File& f)
{
    auto xml = XmlDocument::parse (f);
    if (xml == nullptr) return false;
    auto st = ValueTree::fromXml (*xml);
    const bool lock = pb (apvts, "fxLock");
    for (int i = 0; i < st.getNumChildren(); ++i)
    {
        auto c = st.getChild (i);
        const String id = c.getProperty ("id");
        if (id == "source" || id == "input" || (lock && isFx (id))) continue;
        if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 ((float) c.getProperty ("value")));
    }
    ++presetSerial;
    return true;
}

// ---------------------------------------------------------------- state
void CntntProcessor::getStateInformation (MemoryBlock& dest)
{
    auto st = apvts.copyState();
    ValueTree extra ("CNTNT_EXTRA");
    {
        const ScopedLock l (textLock);
        extra.setProperty ("lines", text.lines.joinIntoString ("\n"), nullptr);
        for (int i = 0; i < 5; ++i) { extra.setProperty ("tag" + String (i), text.tagLabels[(size_t) i], nullptr); extra.setProperty ("tagv" + String (i), text.tagValues[(size_t) i], nullptr); }
        extra.setProperty ("font", text.fontName, nullptr);
    }
    extra.setProperty ("image", imageFile.getFullPathName(), nullptr);
    extra.setProperty ("video", videoFile.getFullPathName(), nullptr);
    extra.setProperty ("fontFile", fontFile.getFullPathName(), nullptr);
    extra.setProperty ("take", takeFile.getFullPathName(), nullptr);
    if (auto c = getClip()) extra.setProperty ("clip", c->sourceFile.getFullPathName(), nullptr);
    extra.setProperty ("in", clipIn.load(), nullptr); extra.setProperty ("out", clipOut.load(), nullptr);
    extra.setProperty ("platform", platform, nullptr); extra.setProperty ("fps", exportFps, nullptr);
    extra.setProperty ("exportFolder", exportFolder.getFullPathName(), nullptr);
    extra.setProperty ("takeStart", takeClipStart, nullptr);
    {
        ValueTree sl ("SETLIST");
        for (auto& it : setlist)
        {
            ValueTree e ("ITEM");
            e.setProperty ("song", it.song.getFullPathName(), nullptr);
            e.setProperty ("factory", it.factory, nullptr);
            e.setProperty ("user", it.userPreset.getFullPathName(), nullptr);
            sl.addChild (e, -1, nullptr);
        }
        extra.addChild (sl, -1, nullptr);
    }
    String t; for (auto& g : tiles) t << g.room << "," << g.style << "," << g.colA << "," << g.colB << ";";
    extra.setProperty ("tiles", t, nullptr);
    st.removeChild (st.getChildWithName ("CNTNT_EXTRA"), nullptr);
    st.addChild (extra, -1, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void CntntProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto st = ValueTree::fromXml (*xml);
    auto extra = st.getChildWithName ("CNTNT_EXTRA");
    st.removeChild (extra, nullptr);
    apvts.replaceState (st);
    // replaceState skips a parameter whose stored value already rounds to the current one (a switch at 0.24
    // counts as "off"), which leaves the host reading 0.24: push every value so the host sees exactly what was saved
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            if (auto* raw = apvts.getRawParameterValue (rp->getParameterID()))
            {
                const float v = rp->convertTo0to1 (raw->load());
                if (std::abs (rp->getValue() - v) > 1.0e-6f) rp->setValueNotifyingHost (v);
            }
    if (extra.isValid())
    {
        {
            const ScopedLock l (textLock);
            text.lines = StringArray::fromLines (extra.getProperty ("lines").toString());
            for (int i = 0; i < 5; ++i)
            {
                if (extra.hasProperty ("tag" + String (i))) text.tagLabels[(size_t) i] = extra.getProperty ("tag" + String (i));
                if (extra.hasProperty ("tagv" + String (i))) text.tagValues[(size_t) i] = extra.getProperty ("tagv" + String (i));
            }
            text.fontName = extra.getProperty ("font");
        }
        const File img (extra.getProperty ("image").toString());
        if (img.existsAsFile()) setUserImage (img);
        videoFile = File (extra.getProperty ("video").toString());
        takeFile = File (extra.getProperty ("take").toString());
        takeClipStart = extra.getProperty ("takeStart", 0.0);
        setlist.clear();
        auto sl = extra.getChildWithName ("SETLIST");
        for (int i = 0; i < sl.getNumChildren(); ++i)
        {
            auto e = sl.getChild (i);
            SetItem it; it.song = File (e.getProperty ("song").toString()); it.factory = e.getProperty ("factory", 0);
            const String u = e.getProperty ("user").toString(); if (u.isNotEmpty()) it.userPreset = File (u);
            setlist.push_back (it);
        }
        const File ff (extra.getProperty ("fontFile").toString()); if (ff.existsAsFile()) setFontFile (ff);
        platform = jlimit (0, (int) platforms().size() - 1, (int) extra.getProperty ("platform", 0));
        exportFps = (int) extra.getProperty ("fps", 30);
        const File ef (extra.getProperty ("exportFolder").toString()); if (ef.isDirectory()) exportFolder = ef;
        auto parts = StringArray::fromTokens (extra.getProperty ("tiles").toString(), ";", "");
        for (int i = 0; i < parts.size() && i < (int) tiles.size(); ++i)
        {
            auto v = StringArray::fromTokens (parts[i], ",", "");
            if (v.size() == 4) tiles[(size_t) i] = { v[0].getIntValue(), v[1].getIntValue(), v[2].getIntValue(), v[3].getIntValue() };
        }
        const File cf (extra.getProperty ("clip").toString());
        const double in = extra.getProperty ("in", 0.0), out = extra.getProperty ("out", 15.0);
        if (cf.existsAsFile())
        {
            pool.addJob ([this, cf, in, out]
            {
                String err; auto c = Clip::load (cf, err);
                if (c == nullptr) return;
                c->analyse();
                MessageManager::callAsync ([this, c, in, out] { setClip (c); clipIn.store (in); clipOut.store (jmin (out, c->length())); });
            });
        }
    }
}

void CntntProcessor::goToSetItem (int i)
{
    if (! isPositiveAndBelow (i, (int) setlist.size())) return;
    setIndex = i;
    const auto& it = setlist[(size_t) i];
    if (it.userPreset.existsAsFile()) loadPresetFile (it.userPreset); else applyFactory (it.factory);
    if (it.song.existsAsFile()) loadAudioFile (it.song);
    setStatus ("Set " + String (i + 1) + ": " + (it.song.existsAsFile() ? it.song.getFileNameWithoutExtension() : getProgramName (it.factory)));
}

AudioProcessorEditor* CntntProcessor::createEditor() { return new CntntEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CntntProcessor(); }
