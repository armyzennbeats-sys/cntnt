#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

namespace cntnt::ui
{
static String timeText (double s)
{
    const int m = (int) (s / 60.0); const double r = s - m * 60.0;
    return String (m) + ":" + String (r, 1).paddedLeft ('0', 4);
}

// ================================================================ ClipBar
void ClipBar::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::panel); g.fillRect (r);
    auto c = p.getClip();
    if (c == nullptr || ! c->ready.load())
    {
        g.setColour (col::dim); g.setFont (Fonts::get().r (14.0f));
        g.drawText (c != nullptr ? "Reading the song..." : "Drop a song here, load one, or press REC and play your DAW",
                    getLocalBounds(), Justification::centred);
        return;
    }
    const double len = c->length();
    const float in = xOf (p.clipIn.load(), len), out = xOf (p.clipOut.load(), len);
    // bars, like the brand board
    const int bars = jmax (1, getWidth() / 6);
    for (int i = 0; i < bars; ++i)
    {
        const int k = (int) ((double) i / bars * c->peaks.size());
        const float v = jmin (1.0f, c->peaks[(size_t) jlimit (0, (int) c->peaks.size() - 1, k)] * 1.15f);
        const float x = i * 6.0f + 2.0f, h = jmax (2.0f, v * (r.getHeight() - 14.0f));
        const bool inside = x >= in && x <= out;
        g.setColour (inside ? col::periwinkle.withAlpha (0.75f) : col::dim.withAlpha (0.55f));
        g.fillRect (x, r.getCentreY() - h * 0.5f, 3.0f, h);
    }
    // the section
    auto sel = Rectangle<float> (in, 1.0f, jmax (2.0f, out - in), r.getHeight() - 2.0f);
    g.setColour (col::royal.withAlpha (0.45f)); g.fillRect (sel);
    g.setColour (col::white); g.drawRect (sel, 3.0f);
    // playhead
    const float ph = xOf (p.clipIn.load() + p.playhead.load(), len);
    g.setColour (col::white); g.fillRect (ph - 1.0f, 0.0f, 2.0f, r.getHeight());
    // beat ticks along the bottom (bars bigger)
    if (c->bpm > 0)
    {
        const double beat = 60.0 / c->bpm;
        int n = 0;
        for (double t = c->firstBeat; t < len && n < 4000; t += beat, ++n)
        {
            const bool bar = n % 4 == 0;
            if (! bar && beat / len * getWidth() < 4) continue;
            g.setColour (col::chrome.withAlpha (bar ? 0.6f : 0.25f));
            g.fillRect (xOf (t, len), r.getBottom() - (bar ? 6.0f : 3.0f), 1.0f, bar ? 6.0f : 3.0f);
        }
    }
}

void ClipBar::mouseMove (const MouseEvent& e)
{
    auto c = p.getClip(); if (c == nullptr) return;
    const double len = c->length();
    const float in = xOf (p.clipIn.load(), len), out = xOf (p.clipOut.load(), len);
    setMouseCursor (std::abs (e.x - in) < 8 || std::abs (e.x - out) < 8 ? MouseCursor::LeftRightResizeCursor
                    : (e.x > in && e.x < out ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor));
}

void ClipBar::mouseDown (const MouseEvent& e)
{
    auto c = p.getClip();
    if (c == nullptr || ! c->ready.load()) { if (onLoad) onLoad(); return; }
    const double len = c->length();
    const float in = xOf (p.clipIn.load(), len), out = xOf (p.clipOut.load(), len);
    grabT = tOf ((float) e.x, len); grabIn = p.clipIn.load(); grabOut = p.clipOut.load();
    if (std::abs (e.x - in) < 8) drag = In;
    else if (std::abs (e.x - out) < 8) drag = Out;
    else if (e.x > in && e.x < out && ! e.mods.isAltDown()) drag = e.getNumberOfClicks() > 1 ? Seek : Move;
    else
    {
        // click outside: start a new section of the same length there
        const double l = grabOut - grabIn;
        const double ni = jlimit (0.0, jmax (0.0, len - l), grabT);
        p.clipIn.store (ni); p.clipOut.store (jmin (len, ni + l));
        p.playhead.store (0); drag = Move; grabIn = ni; grabOut = ni + l;
    }
    if (drag == Seek) p.playhead.store (jmax (0.0, grabT - p.clipIn.load()));
    repaint();
}

void ClipBar::mouseDrag (const MouseEvent& e)
{
    auto c = p.getClip(); if (c == nullptr) return;
    const double len = c->length(), t = tOf ((float) e.x, len);
    // snap to beats unless Shift is held
    auto snap = [&] (double x)
    {
        if (e.mods.isShiftDown() || c->bpm <= 0) return x;
        const double b = 60.0 / c->bpm;
        return c->firstBeat + std::round ((x - c->firstBeat) / b) * b;
    };
    if (drag == In) p.clipIn.store (jlimit (0.0, p.clipOut.load() - 1.0, snap (t)));
    else if (drag == Out) p.clipOut.store (jlimit (p.clipIn.load() + 1.0, jmin (len, p.clipIn.load() + maxSeconds), snap (t)));
    else if (drag == Move)
    {
        const double l = grabOut - grabIn;
        const double ni = jlimit (0.0, len - l, snap (grabIn + (t - grabT)));
        p.clipIn.store (ni); p.clipOut.store (ni + l);
    }
    else if (drag == Seek) p.playhead.store (jlimit (0.0, p.clipOut.load() - p.clipIn.load(), t - p.clipIn.load()));
    repaint();
}

// ================================================================ SendPanel
SendPanel::SendPanel (CntntProcessor& proc) : p (proc)
{
    for (auto* b : { &phone, &upload, &reveal, &close, &stop }) addAndMakeVisible (b);
    phone.setColour (TextButton::buttonColourId, col::royal);
    upload.setColour (TextButton::buttonColourId, col::white); upload.setColour (TextButton::textColourOffId, col::black);
    addAndMakeVisible (info);
    info.setFont (Fonts::get().r (13.0f)); info.setColour (Label::textColourId, col::chrome);
    info.setJustificationType (Justification::topLeft);
    phone.onClick = [this] { startShare(); };
    stop.onClick = [this] { p.share.stop(); url = {}; qr = {}; resized(); repaint(); };
    upload.onClick = [this]
    {
        const auto& pl = platforms()[(size_t) platform];
        if (String (pl.uploadUrl).isNotEmpty()) URL (pl.uploadUrl).launchInDefaultBrowser();
        video.revealToUser();   // so the file is right there to drag into the page
    };
    reveal.onClick = [this] { video.revealToUser(); };
    close.onClick = [this] { if (onClose) onClose(); };
    stop.setVisible (false);
}

void SendPanel::show (const File& v, const File& c, int pl)
{
    video = v; cover = c; platform = pl;
    thumb = ImageFileFormat::loadFrom (cover);
    // a new video: the old link stops
    url = {}; qr = {};
    if (p.share.isRunning()) p.share.stop();
    const auto& P = platforms()[(size_t) platform];
    upload.setButtonText ("Open " + String (P.app) + " upload page");
    upload.setVisible (String (P.uploadUrl).isNotEmpty());
    String tip (P.tip);
    if (String (P.id) == "tiktok" && video.getSize() > 72ll * 1000 * 1000)
        tip << " This file is over 72 MB: the TikTok app on Android won't take it, so post it from tiktok.com on this computer (Open upload page) or from an iPhone.";
    info.setText (tip, dontSendNotification);
    setVisible (true);
    resized(); repaint();
}

void SendPanel::startShare()
{
    const auto& P = platforms()[(size_t) platform];
    url = p.share.share (video, video.getFileNameWithoutExtension(), P.name,
                         String ("Then post it from the ") + P.app + " app" + (String (P.app) == "Other" ? "" : "."));
    if (url.isEmpty())
    {
        info.setText ("Couldn't start sharing: this computer isn't on a network the phone can reach. Use \"Show the file\" and AirDrop, Nearby Share or a cable instead.", dontSendNotification);
        return;
    }
    qr = ShareServer::qrImage (url, 6);
    info.setText ("Scan with your phone's camera. Phone and computer need the same Wi-Fi. The link stops working when you close CNTNT.", dontSendNotification);
    resized(); repaint();
}

void SendPanel::paint (Graphics& g)
{
    g.fillAll (col::black);
    g.setColour (col::line); g.drawRect (getLocalBounds(), 1);
    auto r = getLocalBounds().reduced (24);
    g.setColour (col::white); g.setFont (Fonts::get().b (40.0f));
    g.drawText ("Send it", r.removeFromTop (48), Justification::centredLeft);
    g.setFont (Fonts::get().r (14.0f)); g.setColour (col::chrome);
    const auto sizeMB = video.getSize() / 1048576.0;
    g.drawText (video.getFileName() + "   " + String (sizeMB, 1) + " MB", r.removeFromTop (22), Justification::centredLeft, true);
    r.removeFromTop (10);
    auto media = r.removeFromTop (jmin (300, r.getHeight() - 200));
    auto left = media.removeFromLeft (media.getWidth() / 2 - 6);
    if (thumb.isValid()) g.drawImage (thumb, left.toFloat(), RectanglePlacement::centred);
    media.removeFromLeft (12);
    if (qr.isValid())
    {
        auto q = media.withSizeKeepingCentre (jmin (media.getWidth(), media.getHeight() - 24), jmin (media.getWidth(), media.getHeight() - 24)).withY (media.getY());
        g.drawImage (qr, q.toFloat(), RectanglePlacement::centred, false);
        g.setColour (col::periwinkle); g.setFont (Fonts::get().r (12.0f));
        g.drawText (url, media.getX(), q.getBottom() + 4, media.getWidth(), 18, Justification::centred, true);
        if (p.share.downloads.load() > 0)
        {
            g.setColour (col::white);
            g.drawText ("Saved on phone x" + String (p.share.downloads.load()), media.getX(), q.getBottom() + 22, media.getWidth(), 18, Justification::centred);
        }
    }
}

void SendPanel::resized()
{
    auto r = getLocalBounds().reduced (24);
    r.removeFromTop (48 + 22 + 10);
    r.removeFromTop (jmin (300, r.getHeight() - 200) + 52);
    info.setBounds (r.removeFromTop (56));
    r.removeFromTop (6);
    auto row1 = r.removeFromTop (40);
    phone.setBounds (row1.removeFromLeft (row1.getWidth() / 2 - 3)); row1.removeFromLeft (6); upload.setBounds (row1);
    r.removeFromTop (6);
    auto row2 = r.removeFromTop (40);
    const bool sharing = url.isNotEmpty();
    stop.setVisible (sharing); phone.setVisible (! sharing);
    if (sharing) stop.setBounds (phone.getBounds());
    if (! upload.isVisible()) { auto full = phone.getBounds().getUnion (upload.getBounds()); phone.setBounds (full); stop.setBounds (full); }
    reveal.setBounds (row2.removeFromLeft (row2.getWidth() / 2 - 3)); row2.removeFromLeft (6); close.setBounds (row2);
}

// ================================================================ editor
CntntEditor::CntntEditor (CntntProcessor& proc) : AudioProcessorEditor (proc), p (proc)
{
    setLookAndFeel (&look);
    setWantsKeyboardFocus (true);

    logo.setImage (ImageFileFormat::loadFrom (BinaryData::logo_chrome_png, BinaryData::logo_chrome_pngSize), RectanglePlacement::xLeft | RectanglePlacement::yMid);
    logo.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (logo);
    presetBtn.setColour (TextButton::buttonColourId, Colours::transparentBlack);
    presetBtn.onClick = [this] { presetMenu(); };
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this]
    {
        auto* w = new AlertWindow ("Save look", "Name this look", MessageBoxIconType::NoIcon, this);
        w->setLookAndFeel (&look);
        w->addTextEditor ("name", p.getProgramName (p.getCurrentProgram()) + " mine");
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey)); w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1 && w->getTextEditorContents ("name").trim().isNotEmpty())
            { p.saveUserPreset (w->getTextEditorContents ("name").trim()); p.setStatus ("Saved \"" + w->getTextEditorContents ("name").trim() + "\""); }
        }), true);
    };
    for (auto* b : { &presetBtn, &prevPreset, &nextPreset, &saveBtn }) addAndMakeVisible (b);

    const char* tabNames[] = { "Room", "Body", "Type", "Tags", "FX", "Multiple", "Perform" };
    for (int i = 0; i < 7; ++i)
    {
        auto* b = tabs.add (new TextButton (tabNames[i]));
        b->setColour (TextButton::buttonColourId, col::chip);
        b->setColour (TextButton::textColourOffId, col::black);
        b->setColour (TextButton::buttonOnColourId, col::royal);
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { showTab (i); };
        addAndMakeVisible (b);
    }
    sendBtn.setColour (TextButton::buttonColourId, col::white); sendBtn.setColour (TextButton::textColourOffId, col::black);
    sendBtn.onClick = [this]
    {
        if (exporter.state.load() == Exporter::Done && exporter.result.existsAsFile()) send.show (exporter.result, exporter.cover, p.platform);
        else startExport();
    };
    hideBtn.onClick = [this] { setClean (true); };
    hideBtn.setTooltip ("Hide the controls: just the picture (H). Double-click or Esc to come back.");
    fullBtn.setTooltip ("Full screen for shows and screen recording (F)");
    presetBtn.setTooltip ("Looks: 30 built in, plus the ones you save");
    fullBtn.onClick = [this]
    {
        auto* top = getTopLevelComponent();
        auto& d = Desktop::getInstance();
        d.setKioskModeComponent (d.getKioskModeComponent() == top ? nullptr : top, false);
        setClean (d.getKioskModeComponent() == top);
    };
    for (auto* b : { &sendBtn, &hideBtn }) addAndMakeVisible (b);
    if (CntntProcessor::isStandalone()) addAndMakeVisible (fullBtn);

    // the picture
    addAndMakeVisible (viewer);
    viewer.setInterceptsMouseClicks (false, false);
    gl.setPreferredVersion (OpenGLVersion { 3, 2 });   // core profile: the shaders are GLSL 1.50
    gl.setRenderer (this);
    gl.setContinuousRepainting (true);
    gl.setComponentPaintingEnabled (false);
    gl.attachTo (viewer);

    // hooks the panels call
    hooks.loadPicture = [this] { chooseFile ("Choose a picture or logo", "*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.webp", [this] (const File& f) { loadFile (f); }); };
    hooks.loadVideo = [this] { chooseFile ("Choose a video clip", "*.mp4;*.mov;*.m4v;*.avi;*.wmv", [this] (const File& f) { loadFile (f); }); };
    hooks.loadFont = [this] { chooseFile ("Choose a font", "*.ttf;*.otf", [this] (const File& f) { loadFile (f); }); };
    hooks.toggleCamera = [this] { toggleCamera(); };
    hooks.filmTake = [this] { filmTake(); };
    hooks.cameraOpen = [this] { return camera.isOpen(); };
    hooks.filming = [this] { return filming; };
    hooks.cameraNames = [] { return CameraSource::devices(); };
    hooks.cameraIndex = [this] { return cameraIndex; };
    hooks.setCameraIndex = [this] (int i) { cameraIndex = i; if (camera.isOpen()) { camera.close(); toggleCamera(); } };
    hooks.videoName = [this] { return p.videoFile.getFileName(); };
    hooks.pictureName = [this] { return p.imageFile.getFileName(); };
    hooks.takeName = [this] { return p.takeFile.existsAsFile() ? p.takeFile.getFileName() : String(); };
    hooks.resetFx = [this] { resetFx (false); };
    hooks.randomFx = [this] { resetFx (true); };
    hooks.addSong = [this]
    {
        chooseFile ("Add songs to the setlist", "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a", [this] (const File& f)
        {
            CntntProcessor::SetItem it; it.song = f; it.factory = jmax (0, p.getCurrentProgram());
            p.setlist.push_back (it);
            if (perform) perform->refresh();
        }, true);
    };
    hooks.removeSong = [this]
    {
        if (perform == nullptr) return;
        const int r = perform->selected();
        if (isPositiveAndBelow (r, (int) p.setlist.size())) { p.setlist.erase (p.setlist.begin() + r); perform->refresh(); }
    };

    panelView.setScrollBarsShown (true, false);
    panelView.setScrollBarThickness (8);
    addAndMakeVisible (panelView);

    // clip bar
    addAndMakeVisible (clipBar);
    clipBar.onLoad = [this] { chooseFile ("Choose a song", "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a", [this] (const File& f) { loadFile (f); }); };
    for (auto* l : { &clipName, &clipRange, &status }) addAndMakeVisible (l);
    clipName.setFont (Fonts::get().b (17.0f));
    clipRange.setFont (Fonts::get().r (14.0f)); clipRange.setJustificationType (Justification::centredRight);
    status.setFont (Fonts::get().r (13.0f)); status.setColour (Label::textColourId, col::dim);
    playBtn.setColour (TextButton::buttonColourId, col::royal);
    playBtn.onClick = [this]
    {
        if (p.getClip() == nullptr) { clipBar.onLoad(); return; }
        if (auto* prm = p.apvts.getParameter ("source")) prm->setValueNotifyingHost (1.0f);
        p.clipPlaying.store (! p.clipPlaying.load());
    };
    loopBtn.setClickingTogglesState (true);
    loopBtn.setToggleState (p.loopClip.load(), dontSendNotification);
    loopBtn.onClick = [this] { p.loopClip.store (loopBtn.getToggleState()); };
    recBtn.setClickingTogglesState (false);
    recBtn.setColour (TextButton::buttonOnColourId, col::rec);
    recBtn.setTooltip ("Record what plays through CNTNT. In a DAW: arm, then press play; stop the DAW to finish.");
    recBtn.onClick = [this] { p.armCapture (! (p.captureArmed.load() || p.capturing.load())); };
    loadBtn.onClick = [this] { clipBar.onLoad(); };
    for (int i = 0; i < (int) platforms().size(); ++i) platformBox.addItem (platforms()[(size_t) i].name, i + 1);
    platformBox.setSelectedItemIndex (p.platform, dontSendNotification);
    platformBox.onChange = [this]
    {
        p.platform = jmax (0, platformBox.getSelectedItemIndex());
        const auto& pl = platforms()[(size_t) p.platform];
        clipBar.maxSeconds = pl.maxSeconds;
        fpsBox.setItemEnabled (2, pl.allows60);
        if (! pl.allows60) fpsBox.setSelectedId (1, dontSendNotification);
        p.setStatus (pl.tip);
    };
    fpsBox.addItem ("30 fps", 1); fpsBox.addItem ("60 fps", 2);
    fpsBox.setSelectedId (p.exportFps >= 50 ? 2 : 1, dontSendNotification);
    fpsBox.onChange = [this] { p.exportFps = fpsBox.getSelectedId() == 2 ? 60 : 30; };
    guidesBtn.setToggleState (true, dontSendNotification);
    guidesBtn.setTooltip ("Show where TikTok / Instagram / YouTube put their buttons and captions (never exported)");
    guidesBtn.onClick = [this] { guidesOn = guidesBtn.getToggleState(); };
    exportBtn.onClick = [this] { if (exporter.busy()) exporter.cancel(); else startExport(); };
    for (Component* c : std::initializer_list<Component*> { &playBtn, &loopBtn, &recBtn, &loadBtn, &platformBox, &fpsBox, &guidesBtn, &exportBtn }) addAndMakeVisible (c);
    platformBox.onChange();

    addChildComponent (send);
    send.onClose = [this] { send.setVisible (false); };

    showTab (0);
    setResizable (true, true);
    setResizeLimits (1000, 640, 2800, 1800);
    setSize (1280, 800);
    startTimerHz (20);

   #if JUCE_LINUX
    // development checks only (Linux test builds): load a file, open a tab, run an export
    for (auto& demo : StringArray::fromTokens (SystemStats::getEnvironmentVariable ("CNTNT_DEMO_FILE", {}), ";", ""))
        if (demo.isNotEmpty()) loadFile (File (demo));
    if (auto pl = SystemStats::getEnvironmentVariable ("CNTNT_DEMO_PLATFORM", {}); pl.isNotEmpty()) { platformBox.setSelectedItemIndex (pl.getIntValue()); }
    if (auto len = SystemStats::getEnvironmentVariable ("CNTNT_DEMO_LEN", {}); len.isNotEmpty())
        Timer::callAfterDelay (4000, [this, sp = SafePointer<CntntEditor> (this), l = len.getDoubleValue()] { if (sp) p.clipOut.store (p.clipIn.load() + l); });
    if (auto t = SystemStats::getEnvironmentVariable ("CNTNT_DEMO_TAB", {}); t.isNotEmpty()) showTab (t.getIntValue());
    if (auto pr = SystemStats::getEnvironmentVariable ("CNTNT_DEMO_PRESET", {}); pr.isNotEmpty()) p.setCurrentProgram (pr.getIntValue());
    if (SystemStats::getEnvironmentVariable ("CNTNT_DEMO_EXPORT", {}).isNotEmpty())
        Timer::callAfterDelay (6000, [sp = SafePointer<CntntEditor> (this)] { if (sp) sp->startExport(); });
   #endif
}

CntntEditor::~CntntEditor()
{
    stopTimer();
    if (filming) { camera.stopTake(); filming = false; }
    exporter.cancel();
    gl.detach();
    camera.close(); videoSrc.close(); takeSrc.close();
    panel.reset();
    setLookAndFeel (nullptr);
}

void CntntEditor::showTab (int i)
{
    tab = i;
    for (int k = 0; k < tabs.size(); ++k) tabs[k]->setToggleState (k == i, dontSendNotification);
    panelView.setViewedComponent (nullptr, false);
    perform = nullptr;
    switch (i)
    {
        case 0: panel = std::make_unique<RoomPanel> (p, hooks); break;
        case 1: panel = std::make_unique<BodyPanel> (p, hooks); break;
        case 2: panel = std::make_unique<TypePanel> (p, hooks); break;
        case 3: panel = std::make_unique<TagsPanel> (p, hooks); break;
        case 4: panel = std::make_unique<FxPanel> (p, hooks); break;
        case 5: panel = std::make_unique<MultiplePanel> (p, hooks); break;
        default: { auto pp = std::make_unique<PerformPanel> (p, hooks); perform = pp.get(); panel = std::move (pp); break; }
    }
    panelView.setViewedComponent (panel.get(), false);
    panel->sendLookAndFeelChange();   // controls were made before they had a parent: give them CNTNT's look
    resized();
}

void CntntEditor::paint (Graphics& g)
{
    g.fillAll (col::black);
    if (glError.isNotEmpty())
    {
        auto r = viewer.getBounds().reduced (40);
        g.setColour (col::royal); g.fillRect (r.removeFromTop (6));
        g.setColour (col::white); g.setFont (Fonts::get().b (26.0f));
        g.drawFittedText ("CNTNT can't draw on this graphics card", r.removeFromTop (60), Justification::bottomLeft, 2);
        g.setColour (col::chrome); g.setFont (Fonts::get().r (15.0f));
        g.drawFittedText (glError + ".\nUpdate the graphics driver (Intel, AMD or NVIDIA), or run CNTNT on a computer with a graphics card. "
                          "Over Remote Desktop, open it on the computer itself.", r.removeFromTop (120), Justification::topLeft, 6);
    }
    if (clean) return;
    g.setColour (col::line);
    g.fillRect (0, 63, getWidth(), 1);
    g.fillRect (panelView.getX() - 1, 64, 1, getHeight() - 64);
    // input meter next to REC
    const float m = jmin (1.0f, p.inputMeter.load());
    auto mr = Rectangle<float> ((float) recBtn.getRight() + 6, (float) recBtn.getY() + 4, 4, (float) recBtn.getHeight() - 8);
    g.setColour (col::line); g.fillRect (mr);
    g.setColour (m > 0.95f ? col::rec : col::periwinkle);
    g.fillRect (mr.withTop (mr.getBottom() - mr.getHeight() * m));
    // export progress under the button
    if (exporter.busy())
    {
        auto b = exportBtn.getBounds().toFloat().withTop ((float) exportBtn.getBottom() + 3).withHeight (3);
        g.setColour (col::line); g.fillRect (b);
        g.setColour (col::periwinkle); g.fillRect (b.withWidth (b.getWidth() * exporter.progress()));
    }
}

void CntntEditor::resized()
{
    auto r = getLocalBounds();
    const bool showUi = ! clean;
    for (Component* c : std::initializer_list<Component*> { &logo, &presetBtn, &prevPreset, &nextPreset, &saveBtn, &sendBtn, &hideBtn, &fullBtn, &panelView, &clipBar,
                          &clipName, &clipRange, &status, &playBtn, &loopBtn, &recBtn, &loadBtn, &platformBox, &fpsBox, &guidesBtn, &exportBtn })
        c->setVisible (showUi && (c != &fullBtn || CntntProcessor::isStandalone()));
    for (auto* t : tabs) t->setVisible (showUi);
    if (clean) { viewer.setBounds (r); send.setVisible (false); return; }

    auto top = r.removeFromTop (64);
    logo.setBounds (top.removeFromLeft (180).reduced (24, 18));
    prevPreset.setBounds (top.removeFromLeft (26).reduced (0, 18));
    presetBtn.setBounds (top.removeFromLeft (170).reduced (2, 16));
    nextPreset.setBounds (top.removeFromLeft (26).reduced (0, 18));
    saveBtn.setBounds (top.removeFromLeft (56).reduced (4, 18));
    sendBtn.setBounds (top.removeFromRight (128).reduced (14, 10));
    if (CntntProcessor::isStandalone()) fullBtn.setBounds (top.removeFromRight (64).reduced (3, 16));
    hideBtn.setBounds (top.removeFromRight (64).reduced (3, 16));
    const int tw = jlimit (56, 84, (top.getWidth() - 16) / tabs.size() - 4), tabsW = tabs.size() * (tw + 4);
    auto tr = top.withSizeKeepingCentre (jmin (top.getWidth(), tabsW), 44);
    for (auto* t : tabs) { t->setBounds (tr.removeFromLeft (tw)); tr.removeFromLeft (4); }

    auto right = r.removeFromRight (320);
    panelView.setBounds (right.reduced (20, 16).withTrimmedRight (-14));
    if (panel != nullptr) { panel->setSize (panelView.getWidth() - 14, panel->contentHeight()); }
    send.setBounds (right.withTrimmedTop (0));
    if (send.isVisible()) send.toFront (false);

    auto bottom = r.removeFromBottom (196).reduced (24, 14);
    auto head = bottom.removeFromTop (26);
    clipName.setBounds (head.removeFromLeft (head.getWidth() / 2));
    clipRange.setBounds (head);
    bottom.removeFromTop (6);
    clipBar.setBounds (bottom.removeFromTop (68));
    bottom.removeFromTop (12);
    auto btns = bottom.removeFromTop (44);
    playBtn.setBounds (btns.removeFromLeft (96)); btns.removeFromLeft (6);
    loopBtn.setBounds (btns.removeFromLeft (100)); btns.removeFromLeft (6);
    recBtn.setBounds (btns.removeFromLeft (64)); btns.removeFromLeft (18);
    loadBtn.setBounds (btns.removeFromLeft (100));
    exportBtn.setBounds (btns.removeFromRight (128)); btns.removeFromRight (6);
    fpsBox.setBounds (btns.removeFromRight (84).reduced (0, 4)); btns.removeFromRight (6);
    platformBox.setBounds (btns.removeFromRight (170).reduced (0, 4)); btns.removeFromRight (6);
    guidesBtn.setBounds (btns.removeFromRight (96));
    status.setBounds (bottom.removeFromTop (22));
    viewer.setBounds (r);
}

void CntntEditor::setClean (bool c)
{
    clean = c;
    resized(); repaint();
    if (clean) p.setStatus ("Double-click or press Esc to bring the controls back");
    grabKeyboardFocus();
}

void CntntEditor::mouseDoubleClick (const MouseEvent& e)
{
    if (clean || viewer.getBounds().contains (e.getPosition())) setClean (! clean);
}

// ---------------------------------------------------------------- files
void CntntEditor::chooseFile (const String& title, const String& patterns, std::function<void (const File&)> fn, bool multiple)
{
    chooser = std::make_unique<FileChooser> (title, File::getSpecialLocation (File::userHomeDirectory), patterns);
    auto chooserFlags = FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | (multiple ? FileBrowserComponent::canSelectMultipleItems : 0);
    chooser->launchAsync (chooserFlags, [fn] (const FileChooser& fc) { for (auto& f : fc.getResults()) if (f.existsAsFile()) fn (f); });
}

void CntntEditor::filesDropped (const StringArray& files, int, int)
{
    for (auto& s : files) loadFile (File (s));
}

void CntntEditor::loadFile (const File& f)
{
    if (isAudio (f)) { p.loadAudioFile (f); return; }
    if (isFont (f)) { p.setFontFile (f); if (tab == 2) showTab (2); return; }
    if (isImage (f))
    {
        p.setUserImage (f);
        if (p.imageFile == f) { setParam ("body", (float) BodyImage); p.setStatus ("Picture: " + f.getFileName() + " (also used by the Picture room)"); }
        return;
    }
    if (isVideo (f))
    {
        String err;
        if (! videoSrc.open (f, err)) { p.setStatus ("Can't play " + f.getFileName() + (err.isNotEmpty() ? ": " + err : String())); return; }
        p.videoFile = f;
        setParam ("body", (float) BodyVideo);
        const auto& vi = videoSrc.getInfo();
        p.setStatus ("Video: " + f.getFileName() + "  " + String (vi.width) + " x " + String (vi.height) + ", " + String (vi.duration, 1) + " s");
        // a video with sound and no song loaded: offer its sound as the clip
        if (vi.hasAudio && p.getClip() == nullptr && p.clipLoads.load() == 0)
        {
            std::thread ([this, f, sp = Component::SafePointer<CntntEditor> (this)]
            {
                auto dec = VideoDecoder::create(); VideoInfo vi2; String e;
                auto c = std::make_shared<Clip>();
                if (dec->open (f, vi2, e) && dec->readAudio (48000, c->audio) && c->audio.getNumSamples() > 4800)
                {
                    c->sampleRate = 48000; c->name = f.getFileNameWithoutExtension() + " (sound)"; c->sourceFile = f;
                    c->analyse();
                    MessageManager::callAsync ([this, sp, c] { if (sp && p.getClip() == nullptr && p.clipLoads.load() == 0) p.setClip (c); });
                }
            }).detach();
        }
        return;
    }
    p.setStatus ("CNTNT doesn't know what to do with " + f.getFileName());
}

void CntntEditor::setParam (const char* id, float value)
{
    if (auto* prm = p.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (value)); prm->endChangeGesture(); }
}

// ---------------------------------------------------------------- camera
void CntntEditor::toggleCamera()
{
    if (camera.isOpen()) { if (filming) filmTake(); camera.close(); p.setStatus ("Camera closed"); return; }
    String err;
    if (! camera.open (cameraIndex, err)) { p.setStatus (err); AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "Camera", err); return; }
    setParam ("body", (float) BodyCamera);
    p.setStatus ("Camera on. Key out a plain background in Body > Key out.");
}

void CntntEditor::filmTake()
{
    if (filming)
    {
        const auto f = camera.stopTake();
        filming = false;
        p.clipPlaying.store (false); p.loopClip.store (loopBeforeTake); loopBtn.setToggleState (loopBeforeTake, dontSendNotification);
        if (f.existsAsFile())
        {
            p.takeFile = f;
            String err; takeSrc.open (f, err);
            p.setStatus ("Take saved: " + f.getFileName() + ". Export uses it while Body is Camera and the camera is closed.");
        }
        return;
    }
    if (! camera.isOpen()) toggleCamera();
    if (! camera.isOpen()) return;
    if (p.getClip() == nullptr) { p.setStatus ("Load a song first: the take is filmed in time with the clip"); return; }
    const auto f = CntntProcessor::appFolder ("Takes").getNonexistentChildFile ("take " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".mp4");
    String err;
    if (! camera.startTake (f, 30, err)) { p.setStatus (err); return; }
    filming = true;
    loopBeforeTake = p.loopClip.load();
    p.loopClip.store (false); loopBtn.setToggleState (false, dontSendNotification);
    p.takeClipStart = p.clipIn.load();
    p.playhead.store (0);
    setParam ("source", 1.0f);
    p.clipPlaying.store (true);
    p.setStatus ("Filming... it stops at the end of the clip section");
}

// ---------------------------------------------------------------- presets
void CntntEditor::presetMenu()
{
    PopupMenu m, user;
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i) m.addItem (i + 1, f[(size_t) i].name, true, i == p.getCurrentProgram());
    auto files = p.userPresetFolder().findChildFiles (File::findFiles, false, "*.cntnt");
    files.sort();
    for (int i = 0; i < files.size(); ++i) user.addItem (1000 + i, files[i].getFileNameWithoutExtension());
    if (files.isEmpty()) user.addItem (999, "Nothing saved yet", false);
    m.addSeparator();
    m.addSubMenu ("Your looks", user);
    m.addItem (998, "Open the looks folder");
    m.setLookAndFeel (&look);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (presetBtn), [this, files] (int r)
    {
        if (r <= 0) return;
        if (r == 998) { p.userPresetFolder().startAsProcess(); return; }
        if (r >= 1000) { p.loadPresetFile (files[r - 1000]); presetBtn.setButtonText (files[r - 1000].getFileNameWithoutExtension()); return; }
        p.setCurrentProgram (r - 1);
    });
}

void CntntEditor::stepPreset (int d)
{
    const int n = p.getNumPrograms();
    p.setCurrentProgram ((p.getCurrentProgram() + d + n) % n);
}

void CntntEditor::resetFx (bool random)
{
    Random r;
    const char* amts[] = { "texAmt", "ditAmt", "glassAmt", "trackAmt", "chroma" };
    const char* styles[] = { "texStyle", "ditStyle", "glassStyle", "trackStyle" };
    const char* mods[] = { "texMod", "ditMod", "glassMod", "trackMod", "chromaMod" };
    for (int i = 0; i < 5; ++i)
    {
        // random: one or two effects at a time, so it stays watchable
        setParam (amts[i], random && r.nextFloat() < 0.4f ? 20.0f + r.nextFloat() * 60.0f : 0.0f);
        setParam (mods[i], random && r.nextFloat() < 0.3f ? 1.0f : 0.0f);
        if (i < 4 && random) if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (styles[i]))) setParam (styles[i], (float) r.nextInt (prm->choices.size()));
    }
    if (! random) { setParam ("strobe", 0); setParam ("invert", 0); }
}

// ---------------------------------------------------------------- export
void CntntEditor::startExport()
{
    if (glError.isNotEmpty()) { p.setStatus ("Export needs OpenGL 3.2 graphics: " + glError); return; }
    auto c = p.getClip();
    if (c == nullptr || ! c->ready.load())
    {
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "Export video",
            "Export follows a song. Load or drop the track (or press REC and play your DAW), pick the section in the clip bar, then export.");
        return;
    }
    ExportJob j;
    j.platform = p.platform; j.fps = p.exportFps;
    j.start = p.clipIn.load(); j.length = p.clipOut.load() - p.clipIn.load();
    j.clip = c;
    { const ScopedLock l (p.textLock); j.text = p.text; j.tiles = p.tiles; }
    j.userImage = p.userImage;
    const int body = roundToInt (p.apvts.getRawParameterValue ("body")->load());
    if (body == BodyVideo && p.videoFile.existsAsFile()) { j.bodyVideo = p.videoFile; j.bodyVideoOffset = 0; }
    if (body == BodyCamera && p.takeFile.existsAsFile()) { j.bodyVideo = p.takeFile; j.bodyVideoOffset = jmax (0.0, j.start - p.takeClipStart); }
    if (body == BodyCamera && ! p.takeFile.existsAsFile())
        p.setStatus ("No take yet: the export shows the room without you. Use Body > Film a take.");
    const auto& pl = platforms()[(size_t) p.platform];
    if (j.length > pl.maxSeconds) p.setStatus (String (pl.name) + " takes up to " + String ((int) pl.maxSeconds) + " s: the export is cut to that.");
    const String base = File::createLegalFileName (c->name + " " + String (pl.name).replace (":", "x") + " " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M"));
    j.outFile = p.exportFolder.getChildFile (pl.id).getNonexistentChildFile (base, ".mp4");
    String err;
    if (! exporter.start (std::move (j), err)) { p.setStatus (err); return; }
    send.setVisible (false);
    p.setStatus ("Exporting for " + String (pl.name) + "...");
}

// ---------------------------------------------------------------- keys (perform)
bool CntntEditor::keyPressed (const KeyPress& k)
{
    const auto c = k.getTextCharacter();
    if (k == KeyPress::escapeKey) { if (Desktop::getInstance().getKioskModeComponent() == getTopLevelComponent()) fullBtn.onClick(); setClean (false); return true; }
    if (c >= '1' && c <= '9') { p.goToSetItem (c - '1'); if (perform) perform->refresh(); return true; }
    if (k == KeyPress::spaceKey) { playBtn.onClick(); return true; }
    if (k == KeyPress::leftKey) { stepPreset (-1); return true; }
    if (k == KeyPress::rightKey) { stepPreset (1); return true; }
    auto bumpStyle = [this] (int d) { auto* prm = p.apvts.getParameter ("style"); setParam ("style", (float) ((roundToInt (prm->convertFrom0to1 (prm->getValue())) + d + 8) % 8)); };
    if (k == KeyPress::upKey) { bumpStyle (1); return true; }
    if (k == KeyPress::downKey) { bumpStyle (-1); return true; }
    if (c == 'h' || c == 'H') { setClean (! clean); return true; }
    if ((c == 'f' || c == 'F') && CntntProcessor::isStandalone()) { fullBtn.onClick(); return true; }
    if (c == 'c' || c == 'C') { setParam ("cycColour", p.apvts.getRawParameterValue ("cycColour")->load() > 0.5f ? 0.0f : 1.0f); return true; }
    if (c == 's' || c == 'S') { strobeHeld = true; return true; }
    if (c == 'i' || c == 'I') { invertFlash = true; return true; }
    return false;
}

bool CntntEditor::keyStateChanged (bool)
{
    if (strobeHeld.load() && ! KeyPress::isKeyCurrentlyDown ('s') && ! KeyPress::isKeyCurrentlyDown ('S')) strobeHeld = false;
    return false;
}

// ---------------------------------------------------------------- timer (message thread)
void CntntEditor::timerCallback()
{
    // camera and video frames for the GL thread
    auto c = p.getClip();
    const double clipT = p.clipIn.load() + p.playhead.load();
    const bool clipMode = p.apvts.getRawParameterValue ("source")->load() > 0.5f && c != nullptr;
    const double wall = (Time::getMillisecondCounterHiRes() - startMs) * 0.001;
    if (videoSrc.isOpen()) videoSrc.setTime (clipMode ? clipT - p.clipIn.load() : wall);
    if (! camera.isOpen() && p.takeFile.existsAsFile())
    {
        if (! takeSrc.isOpen() || takeSrc.getFile() != p.takeFile) { String e; takeSrc.open (p.takeFile, e); }
        takeSrc.setTime (jmax (0.0, clipT - p.takeClipStart));
    }
    if (! p.videoFile.existsAsFile() && videoSrc.isOpen()) videoSrc.close();
    if (p.videoFile.existsAsFile() && (! videoSrc.isOpen() || videoSrc.getFile() != p.videoFile)) { String e; videoSrc.open (p.videoFile, e); }

    // the take stops at the end of the section
    if (filming && ! p.clipPlaying.load()) filmTake();

    // labels
    if (c != nullptr && c->ready.load())
    {
        clipName.setText (c->name, dontSendNotification);
        const double in = p.clipIn.load(), out = p.clipOut.load();
        clipRange.setText ("Clip " + timeText (in) + " to " + timeText (out) + ", " + String (out - in, 1) + " seconds   " + String (roundToInt (c->bpm)) + " BPM",
                           dontSendNotification);
    }
    else { clipName.setText (c != nullptr ? "Reading..." : "No song yet", dontSendNotification); clipRange.setText ({}, dontSendNotification); }
    playBtn.setButtonText (p.clipPlaying.load() ? "Stop" : "Play");
    const bool rec = p.captureArmed.load() || p.capturing.load();
    recBtn.setToggleState (rec, dontSendNotification);
    recBtn.setButtonText (p.capturing.load() ? timeText (p.captureSeconds()) : "REC");
    if (p.statusSerial.load() != lastStatus) { lastStatus = p.statusSerial.load(); status.setText (p.status, dontSendNotification); }
    if (p.presetSerial.load() != lastPresetSerial)
    {
        lastPresetSerial = p.presetSerial.load();
        presetBtn.setButtonText (p.getProgramName (p.getCurrentProgram()));
        if (tab != 6 && tab != 2 && tab != 3) showTab (tab);   // rebuild so choice lists (styles) follow
    }
    exportBtn.setButtonText (exporter.busy() ? "Cancel " + String (roundToInt (exporter.progress() * 100)) + " %" : "Export video");
    if (exporter.finishedSerial() != lastExportSerial)
    {
        lastExportSerial = exporter.finishedSerial();
        if (exporter.state.load() == Exporter::Done)
        {
            p.setStatus ("Saved " + exporter.result.getFileName());
            send.show (exporter.result, exporter.cover, p.platform);
            send.toFront (false);
            resized();
        }
        else if (exporter.state.load() != Exporter::Cancelled) p.setStatus ("Export failed: " + exporter.error);
        else p.setStatus ("Export cancelled");
    }

    // PERFORM: change look on its own every N bars
    if (perform != nullptr && perform->autoOn())
    {
        const int beat = lastBeatSeen.load();
        const int mark = beat / (4 * perform->autoBars());
        if (beat > -1000 && mark != autoBarMark) { if (autoBarMark != -1) stepPreset (1); autoBarMark = mark; }
    }
    clipBar.repaint();
    repaint (exportBtn.getBounds().withHeight (exportBtn.getHeight() + 8));
    repaint (recBtn.getRight(), recBtn.getY(), 14, recBtn.getHeight());
}

// ---------------------------------------------------------------- GL thread
void CntntEditor::newOpenGLContextCreated()
{
    renderer = std::make_unique<Renderer> (gl);
    String err;
    if (! renderer->init (err))
    {
        renderer.reset();
        MessageManager::callAsync ([sp = Component::SafePointer<CntntEditor> (this), err]
        {
            if (sp == nullptr) return;
            sp->glError = err.upToFirstOccurrenceOf ("\n", false, false);
            sp->gl.detach();   // stop trying; the editor paints a message where the picture would be
            sp->p.setStatus ("Graphics: " + sp->glError);
            sp->repaint();
        });
        return;
    }
    glImageSerial = -1;
    rendererReady = 1;
}

void CntntEditor::openGLContextClosing()
{
    exporter.cancel();
    exporter.step (gl, p.apvts, 1);   // let it close the file
    exporter.releaseGL();
    renderer.reset();
    lastTex = 0;
    rendererReady = 0;
}

void CntntEditor::renderOpenGL()
{
    using namespace juce::gl;
    const float scale = (float) gl.getRenderingScale();
    const int fbW = roundToInt (scale * viewer.getWidth()), fbH = roundToInt (scale * viewer.getHeight());
    glViewport (0, 0, fbW, fbH);
    glClearColor (0, 0, 0, 1); glClear (GL_COLOR_BUFFER_BIT);
    if (renderer == nullptr || fbW < 8 || fbH < 8) return;

    // export first, in slices; while it runs the preview updates less often so the export gets the time
    if (exporter.busy())
    {
        exporter.step (gl, p.apvts, 45.0);
        if (++exportTick % 4 != 0 && lastTex != 0)
        {
            gl.extensions.glBindFramebuffer (GL_FRAMEBUFFER, 0);
            glViewport (0, 0, fbW, fbH); glClearColor (0, 0, 0, 1); glClear (GL_COLOR_BUFFER_BIT);
            renderer->present (lastTex, previewW.load(), previewH.load(), { 0, 0, fbW, fbH }, fbW, fbH);
            return;
        }
    }

    if (p.imageSerial.load() != glImageSerial) { glImageSerial = p.imageSerial.load(); renderer->setUserImage (p.userImage); }

    // music: live input, or the clip at the playhead
    std::array<float, 2048> wave {};
    Features f; double t;
    auto c = p.getClip();
    const bool clipMode = p.apvts.getRawParameterValue ("source")->load() > 0.5f && c != nullptr && c->ready.load();
    if (clipMode)
    {
        t = p.clipIn.load() + p.playhead.load();
        f = c->featuresAt (t); c->waveAt (t, wave.data());
    }
    else
    {
        const auto live = p.getLive();
        f = live.features; wave = live.wave;
        t = (Time::getMillisecondCounterHiRes() - startMs) * 0.001;
    }
    lastBeatSeen = f.beatIndex;

    const auto& pl = platforms()[(size_t) jlimit (0, (int) platforms().size() - 1, p.platform)];
    TextContent text; std::vector<GridTile> tiles;
    { const ScopedLock l (p.textLock); text = p.text; tiles = p.tiles; }
    VisualState vs = buildVisualState (p.apvts, text, f, t);
    applyLayout (vs, p.apvts, tiles, pl.safe, guidesOn.load() && ! clean, f.beatIndex);
    if (strobeHeld.load()) vs.fx.strobe = f.beatPhase < 0.5f ? 0.9f : 0.0f;
    if (invertFlash.exchange (false)) vs.fx.invert = 1.0f;

    // BODY media
    MediaFrame mf;
    if (vs.body == BodyCamera)
    {
        if (camera.isOpen()) { if (camera.latest (glMedia, camSerial)) mf.changed = true; }
        else if (takeSrc.isOpen() && takeSrc.latest (glMedia, takeSerial)) mf.changed = true;
        if (glMedia.isValid()) mf.image = &glMedia;
    }
    else if (vs.body == BodyVideo && videoSrc.isOpen())
    {
        if (videoSrc.latest (glMedia, vidSerial)) mf.changed = true;
        if (glMedia.isValid()) mf.image = &glMedia;
    }

    // preview size: the platform's shape fitted into the window, capped for speed
    const float a = (float) pl.width / (float) pl.height;
    int w = fbW, h = roundToInt (fbW / a);
    if (h > fbH) { h = fbH; w = roundToInt (fbH * a); }
    const float cap = 1280.0f / (float) jmax (w, h);
    if (cap < 1.0f) { w = roundToInt (w * cap); h = roundToInt (h * cap); }
    w = jmax (16, w & ~1); h = jmax (16, h & ~1);
    previewW = w; previewH = h;

    const unsigned int tex = renderer->render (vs, f, t, wave.data(), mf, w, h, true);
    lastTex = tex;
    gl.extensions.glBindFramebuffer (GL_FRAMEBUFFER, 0);
    glViewport (0, 0, fbW, fbH);
    glClearColor (0, 0, 0, 1); glClear (GL_COLOR_BUFFER_BIT);
    renderer->present (tex, w, h, { 0, 0, fbW, fbH }, fbW, fbH);
}
} // namespace cntnt::ui
