// The right-hand panels, one per tab. Rows: a label on the left, the control on the right.
#pragma once
#include "Look.h"
#include "PluginProcessor.h"

namespace cntnt::ui
{
using APVTS = AudioProcessorValueTreeState;

// things a panel asks the editor to do (files, camera, export...)
struct Hooks
{
    std::function<void()> loadPicture, loadVideo, loadFont, toggleCamera, filmTake, addSong, removeSong, resetFx, randomFx, refresh;
    std::function<bool()> cameraOpen, filming;
    std::function<StringArray()> cameraNames; std::function<int()> cameraIndex; std::function<void (int)> setCameraIndex;
    std::function<String()> videoName, pictureName, takeName;
};

class Panel : public Component
{
public:
    Panel (CntntProcessor& proc, Hooks& h) : p (proc), st (proc.apvts), hooks (h) {}

    int contentHeight() const { return y + 16; }

    void resized() override
    {
        const int w = getWidth();
        for (auto& r : rows)
        {
            if (r.label) r.label->setBounds (0, r.y, r.full ? w : 104, r.h);
            int x = (r.full || r.label == nullptr) ? 0 : 108;
            const int cw = w - x;
            if (r.full && r.label && r.items.size() > 0) x = 0;
            // items share the control area; fixed widths first
            int fixed = 0, flex = 0;
            for (auto& it : r.items) { if (it.w > 0) fixed += it.w + 6; else ++flex; }
            const int flexW = flex > 0 ? jmax (20, (cw - fixed - 6 * (flex - 1)) / flex) : 0;
            int cx = x;
            const int top = r.label && r.full ? r.y + 22 : r.y;
            const int ih = r.label && r.full ? r.h - 22 : r.h;
            for (auto& it : r.items)
            {
                const int iw = it.w > 0 ? it.w : flexW;
                it.c->setBounds (cx, top, iw, ih);
                cx += iw + 6;
            }
        }
    }
    void paint (Graphics& g) override
    {
        g.setColour (col::line);
        for (auto& r : rows) if (r.divider) g.fillRect (0, r.y - 8, getWidth(), 1);
    }

protected:
    struct Item { Component* c; int w; };
    struct Row { Label* label = nullptr; std::vector<Item> items; int y = 0, h = 30; bool full = false, divider = false; };

    template <typename T, typename... A> T& own (A&&... a) { auto* c = new T (std::forward<A> (a)...); owned.add (c); addAndMakeVisible (c); return *c; }

    Label& label (const String& text, bool bold = false, float size = 14.0f)
    {
        auto& l = own<Label> (String(), text);
        l.setFont (bold ? Fonts::get().b (size) : Fonts::get().r (size));
        l.setColour (Label::textColourId, bold ? col::white : col::chrome);
        l.setMinimumHorizontalScale (0.7f);
        return l;
    }
    void heading (const String& t, bool divider = true)
    {
        if (divider && y > 0) y += 10;
        Row r; r.label = &label (t, true, 20.0f); r.h = 28; r.y = y; r.full = true; r.divider = divider && y > 0; rows.push_back (r); y += r.h + 6;
    }
    void note (const String& t, int lines = 2)
    {
        Row r; auto& l = label (t); l.setFont (Fonts::get().r (13.0f)); l.setColour (Label::textColourId, col::dim);
        l.setJustificationType (Justification::topLeft);
        r.label = &l; r.h = 18 * lines; r.y = y; r.full = true; rows.push_back (r); y += r.h + 6;
    }
    void row (const String& name, std::vector<Item> items, int h = 30)
    {
        Row r; if (name.isNotEmpty()) r.label = &label (name); r.items = std::move (items); r.y = y; r.h = h; rows.push_back (r); y += h + 8;
    }
    void fullRow (std::vector<Item> items, int h = 34)
    {
        Row r; r.items = std::move (items); r.y = y; r.h = h; r.full = true; rows.push_back (r); y += h + 8;
    }

    ComboBox& combo (const String& id)
    {
        auto& c = own<ComboBox>();
        if (auto* ch = dynamic_cast<AudioParameterChoice*> (st.getParameter (id))) c.addItemList (ch->choices, 1);
        comboAtt.add (new APVTS::ComboBoxAttachment (st, id, c));
        c.setTitle (st.getParameter (id)->getName (64));
        return c;
    }
    ComboBox& comboItems (const String& id, const StringArray& items)
    {
        auto& c = own<ComboBox>();
        c.addItemList (items, 1);
        comboAtt.add (new APVTS::ComboBoxAttachment (st, id, c));
        c.setTitle (st.getParameter (id)->getName (64));
        return c;
    }
    ToggleButton& toggle (const String& id, const String& text = {})
    {
        auto& b = own<ToggleButton> (text);
        buttonAtt.add (new APVTS::ButtonAttachment (st, id, b));
        b.setTitle (st.getParameter (id)->getName (64));
        return b;
    }
    Slider& slider (const String& id)
    {
        auto& s = own<Slider> (Slider::LinearHorizontal, Slider::TextBoxRight);
        s.setTextBoxStyle (Slider::TextBoxRight, false, 58, 20);
        sliderAtt.add (new APVTS::SliderAttachment (st, id, s));
        s.setTitle (st.getParameter (id)->getName (64));
        return s;
    }
    Slider& knob (const String& id)
    {
        auto& s = own<Slider> (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow);
        s.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 18);
        s.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        sliderAtt.add (new APVTS::SliderAttachment (st, id, s));
        s.setTitle (st.getParameter (id)->getName (64));
        return s;
    }
    ColourBox& colour (const String& id) { return own<ColourBox> (st, id); }
    TextButton& button (const String& text, std::function<void()> fn)
    {
        auto& b = own<TextButton> (text);
        b.onClick = std::move (fn);
        return b;
    }

    CntntProcessor& p; APVTS& st; Hooks& hooks;
    int y = 0;
    std::vector<Row> rows;
    // controls first, attachments after: members die in reverse order, so the attachments let go
    // of their controls before the controls are deleted
    OwnedArray<Component> owned;
    OwnedArray<APVTS::SliderAttachment> sliderAtt;
    OwnedArray<APVTS::ButtonAttachment> buttonAtt;
    OwnedArray<APVTS::ComboBoxAttachment> comboAtt;
};

// ---------------------------------------------------------------- ROOM
class RoomPanel : public Panel, private AudioProcessorValueTreeState::Listener
{
public:
    RoomPanel (CntntProcessor& proc, Hooks& h) : Panel (proc, h)
    {
        heading ("Room", false);
        row ("Room", { { &combo ("room"), 0 } });
        auto& styleBox = own<ComboBox>(); styleCombo = &styleBox;
        fillStyles();
        comboAtt.add (new APVTS::ComboBoxAttachment (st, "style", styleBox));
        auto& prev = button ("<", [this] { stepStyle (-1); });
        auto& next = button (">", [this] { stepStyle (1); });
        row ("Style", { { &prev, 30 }, { &styleBox, 0 }, { &next, 30 } });
        auto& k = knob ("knob"); auto& in = knob ("input"); auto& it = knob ("intensity");
        k.setTooltip ("The mode knob: what it does depends on the room (zoom, speed, density...)");
        in.setTooltip ("Input: how hard the music drives the picture (-20 to +20 dB)");
        it.setTooltip ("Intensity: how much the picture moves with the music");
        fullRow ({ { &k, 0 }, { &in, 0 }, { &it, 0 } }, 112);
        auto& kl = label ("Mode", false, 12.0f), &il = label ("Input", false, 12.0f), &tl = label ("Intensity", false, 12.0f);
        for (auto* l : { &kl, &il, &tl }) l->setJustificationType (Justification::centred);
        fullRow ({ { &kl, 0 }, { &il, 0 }, { &tl, 0 } }, 16);
        row ("Colours", { { &colour ("colA"), 40 }, { &colour ("colB"), 40 }, { &colour ("colC"), 40 } }, 30);
        heading ("Cycle");
        row ("", { { &toggle ("cycStyle", "Cycle styles"), 0 } });
        row ("", { { &toggle ("cycColour", "Cycle colours"), 0 } });
        row ("Every", { { &combo ("cycEvery"), 0 } });
        heading ("Music in");
        row ("Source", { { &combo ("source"), 0 } });
        note ("Live: whatever plays through CNTNT in your DAW. Clip: the song or recording in the clip bar, which is what Export uses.", 3);
        st.addParameterListener ("room", this);
    }
    ~RoomPanel() override { st.removeParameterListener ("room", this); }

private:
    void fillStyles()
    {
        const int room = roundToInt (st.getRawParameterValue ("room")->load());
        const int sel = styleCombo->getSelectedItemIndex();
        styleCombo->clear (dontSendNotification);
        for (int v = 0; v < 8; ++v) styleCombo->addItem (String (v + 1) + "  " + styleName (room, v), v + 1);
        styleCombo->setSelectedItemIndex (sel >= 0 ? sel : roundToInt (st.getRawParameterValue ("style")->load()), dontSendNotification);
    }
    void stepStyle (int d)
    {
        auto* prm = st.getParameter ("style");
        const int v = (roundToInt (prm->convertFrom0to1 (prm->getValue())) + d + 8) % 8;
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v)); prm->endChangeGesture();
    }
    void parameterChanged (const String&, float) override { MessageManager::callAsync ([sp = SafePointer<RoomPanel> (this)] { if (sp) sp->fillStyles(); }); }
    ComboBox* styleCombo = nullptr;
};

// ---------------------------------------------------------------- BODY
class BodyPanel : public Panel, private Timer
{
public:
    BodyPanel (CntntProcessor& proc, Hooks& h) : Panel (proc, h)
    {
        heading ("Body", false);
        row ("Show", { { &combo ("body"), 0 } });
        heading ("Dancers");
        row ("Dancers", { { &combo ("dancers"), 0 } });
        row ("Dance", { { &combo ("dance"), 0 } });
        row ("Energy", { { &slider ("energy"), 0 } });
        heading ("Picture, video, camera");
        pic = &button ("Load picture", [this] { hooks.loadPicture(); });
        vid = &button ("Load video", [this] { hooks.loadVideo(); });
        fullRow ({ { pic, 0 }, { vid, 0 } });
        cam = &own<ComboBox>();
        cam->onChange = [this] { hooks.setCameraIndex (cam->getSelectedItemIndex()); };
        camBtn = &button ("Open", [this] { hooks.toggleCamera(); });
        row ("Camera", { { cam, 0 }, { camBtn, 70 } });
        take = &button ("Film a take with the clip", [this] { hooks.filmTake(); });
        fullRow ({ { take, 0 } });
        info = &label (""); info->setFont (Fonts::get().r (12.0f)); info->setColour (Label::textColourId, col::dim);
        fullRow ({ { info, 0 } }, 34);
        info->setJustificationType (Justification::topLeft);
        row ("Size", { { &slider ("mScale"), 0 } });
        row ("Left/right", { { &slider ("mX"), 0 } });
        row ("Up/down", { { &slider ("mY"), 0 } });
        row ("Pulse", { { &slider ("mPulse"), 0 } });
        row ("Key out", { { &combo ("mKey"), 0 } });
        row ("Key amount", { { &slider ("mKeyAmt"), 0 } });
        row ("", { { &toggle ("mFill", "Fill the frame"), 0 } });
        row ("", { { &toggle ("mMirror", "Mirror the camera"), 0 } });
        note ("Key out removes a plain background (a dark room, a blue or green sheet) so the room shows behind you.", 3);
        refreshCams();
        startTimerHz (4);
    }

private:
    void refreshCams()
    {
        const auto names = hooks.cameraNames();
        cam->clear (dontSendNotification);
        if (names.isEmpty()) cam->addItem ("No camera found", 1);
        else cam->addItemList (names, 1);
        cam->setSelectedItemIndex (jlimit (0, jmax (0, names.size() - 1), hooks.cameraIndex()), dontSendNotification);
    }
    void timerCallback() override
    {
        camBtn->setButtonText (hooks.cameraOpen() ? "Close" : "Open");
        take->setButtonText (hooks.filming() ? "Stop filming" : "Film a take with the clip");
        take->setToggleState (hooks.filming(), dontSendNotification);
        String s;
        if (hooks.pictureName().isNotEmpty()) s << "Picture: " << hooks.pictureName() << "\n";
        if (hooks.videoName().isNotEmpty()) s << "Video: " << hooks.videoName() << "\n";
        if (hooks.takeName().isNotEmpty()) s << "Take: " << hooks.takeName();
        if (s.isEmpty()) s = "Drop a picture or video anywhere on CNTNT.";
        info->setText (s.trim(), dontSendNotification);
    }
    TextButton *pic, *vid, *camBtn, *take; ComboBox* cam; Label* info;
};

// ---------------------------------------------------------------- TYPE
class TypePanel : public Panel
{
public:
    TypePanel (CntntProcessor& proc, Hooks& h) : Panel (proc, h)
    {
        heading ("Type", false);
        row ("", { { &toggle ("typeOn", "Show text"), 0 } });
        auto& ed = own<TextEditor>(); lines = &ed;
        ed.setMultiLine (true, true); ed.setReturnKeyStartsNewLine (true);
        ed.setFont (Fonts::get().r (15.0f));
        ed.setText (p.getText().lines.joinIntoString ("\n"), false);
        ed.onTextChange = [this] { const ScopedLock l (p.textLock); p.text.lines = StringArray::fromLines (lines->getText()); p.text.lines.removeEmptyStrings(); if (p.text.lines.isEmpty()) p.text.lines.add (" "); };
        ed.setTitle ("Text lines");
        note ("One line per row: title, artist, release date, a hook from the lyrics.", 2);
        fullRow ({ { &ed, 0 } }, 104);
        row ("Line change", { { &combo ("lineAuto"), 0 } });
        auto& ln = slider ("line"); ln.setTextBoxStyle (Slider::TextBoxRight, false, 40, 20);
        ln.textFromValueFunction = [] (double v) { return String (roundToInt (v) + 1); };
        row ("Line", { { &ln, 0 } });
        row ("Animation", { { &combo ("anim"), 0 } });
        row ("Style", { { &combo ("tStyle"), 0 } });
        row ("", { { &toggle ("cycTStyle", "Cycle styles"), 0 } });
        row ("Position", { { &combo ("tPos"), 0 } });
        row ("Size", { { &slider ("tSize"), 0 } });
        row ("Text / box", { { &colour ("tColour"), 40 }, { &colour ("tBox"), 40 } });
        heading ("Font");
        auto& fc = own<ComboBox>(); fonts = &fc;
        fc.addItem ("Heros (CNTNT)", 1);
        fc.addSeparator();
        families = Font::findAllTypefaceNames();
        for (int i = 0; i < families.size(); ++i) fc.addItem (families[i], i + 2);
        const auto cur = p.getText();
        if (cur.customFace != nullptr) { fc.addItem (p.fontFile.getFileNameWithoutExtension() + " (file)", 100000); fc.setSelectedId (100000, dontSendNotification); }
        else fc.setSelectedId (cur.fontName.isEmpty() ? 1 : families.indexOf (cur.fontName) + 2, dontSendNotification);
        fc.onChange = [this]
        {
            const int id = fonts->getSelectedId();
            if (id == 100000) return;
            const ScopedLock l (p.textLock);
            p.text.customFace = nullptr;
            p.text.fontName = id <= 1 ? String() : families[id - 2];
        };
        row ("Font", { { &fc, 0 } });
        fullRow ({ { &button ("Load a font file (TTF / OTF)", [this] { hooks.loadFont(); }), 0 } });
        note ("Fonts come from your computer, or drop a TTF/OTF on CNTNT. Heros is built in.", 2);
    }
private:
    TextEditor* lines; ComboBox* fonts; StringArray families;
};

// ---------------------------------------------------------------- TAGS
class TagsPanel : public Panel
{
public:
    TagsPanel (CntntProcessor& proc, Hooks& h) : Panel (proc, h)
    {
        heading ("Tags", false);
        row ("", { { &toggle ("tagsOn", "Show tags"), 0 } });
        row ("Style", { { &combo ("tagStyle"), 0 } });
        heading ("Parts");
        const char* ids[] = { "tagVox", "tagBass", "tagKick", "tagHats", "tagSnare" };
        const auto t = p.getText();
        for (int i = 0; i < 5; ++i)
        {
            auto& onB = toggle (ids[i]);
            auto& ed = own<TextEditor>();
            ed.setFont (Fonts::get().r (14.0f)); ed.setText (t.tagLabels[(size_t) i], false);
            ed.setTitle ("Tag label " + String (i + 1));
            ed.onTextChange = [this, i, &ed] { const ScopedLock l (p.textLock); p.text.tagLabels[(size_t) i] = ed.getText().substring (0, 24); };
            auto& v = own<ComboBox>(); v.addItemList ({ "Label only", "+ level", "+ tempo" }, 1);
            v.setSelectedItemIndex (t.tagValues[(size_t) i], dontSendNotification);
            v.onChange = [this, i, &v] { const ScopedLock l (p.textLock); p.text.tagValues[(size_t) i] = v.getSelectedItemIndex(); };
            row ("", { { &onB, 44 }, { &ed, 0 }, { &v, 92 } });
        }
        note ("Turn a part off to hide its tag. The picture keeps moving to the rest. Rename a tag to anything: your name, the song, a feature.", 4);
    }
};

// ---------------------------------------------------------------- FX
class FxPanel : public Panel
{
public:
    FxPanel (CntntProcessor& proc, Hooks& h) : Panel (proc, h)
    {
        heading ("FX", false);
        const char* names[] = { "Texture", "Dither", "Glass", "Track" };
        const char* amt[] = { "texAmt", "ditAmt", "glassAmt", "trackAmt" };
        const char* sty[] = { "texStyle", "ditStyle", "glassStyle", "trackStyle" };
        const char* mod[] = { "texMod", "ditMod", "glassMod", "trackMod" };
        for (int i = 0; i < 4; ++i)
        {
            row (names[i], { { &slider (amt[i]), 0 } });
            auto& m = toggle (mod[i], "Mod");
            m.setTooltip ("Mod: on the beat the effect strobes and jumps to a random amount");
            row ("", { { &combo (sty[i]), 0 }, { &m, 80 } });
        }
        row ("Chroma", { { &slider ("chroma"), 0 } });
        row ("", { { &toggle ("chromaMod", "Mod"), 80 } });
        row ("Strobe", { { &combo ("strobe"), 0 } });
        row ("Invert", { { &combo ("invert"), 0 } });
        heading ("Keep");
        row ("", { { &toggle ("fxLock", "Lock FX when changing presets"), 0 } });
        fullRow ({ { &button ("Random FX", [this] { hooks.randomFx(); }), 0 }, { &button ("Reset FX", [this] { hooks.resetFx(); }), 0 } });
        note ("Strobe and invert flash the screen. Keep them off for viewers sensitive to flashing.", 2);
    }
};

// ---------------------------------------------------------------- MULTIPLE
class MultiplePanel : public Panel, private AudioProcessorValueTreeState::Listener
{
public:
    MultiplePanel (CntntProcessor& proc, Hooks& h) : Panel (proc, h)
    {
        heading ("Multiple", false);
        row ("Layout", { { &combo ("grid"), 0 } });
        row ("", { { &toggle ("gridLink", "Link: all tiles follow the main room"), 0 } });
        heading ("Tile");
        tile = &own<ComboBox>();
        tile->onChange = [this] { show(); };
        row ("Tile", { { tile, 0 } });
        room = &own<ComboBox>(); room->addItemList (choices::rooms, 1);
        room->onChange = [this] { edit ([this] (GridTile& t) { t.room = room->getSelectedItemIndex(); }); fillStyles(); };
        row ("Room", { { room, 0 } });
        style = &own<ComboBox>();
        style->onChange = [this] { edit ([this] (GridTile& t) { t.style = jmax (0, style->getSelectedItemIndex()); }); };
        row ("Style", { { style, 0 } });
        auto& ca = own<ColourBox> ([this] { return cur().colA; }, [this] (int i) { edit ([i] (GridTile& t) { t.colA = i; }); });
        auto& cb = own<ColourBox> ([this] { return cur().colB; }, [this] (int i) { edit ([i] (GridTile& t) { t.colB = i; }); });
        row ("Colours", { { &ca, 40 }, { &cb, 40 } });
        fullRow ({ { &button ("Shuffle all tiles", [this] { shuffle(); }), 0 } });
        note ("Turn Link off to give each tile its own room, style and colours. Up to 36 tiles.", 2);
        st.addParameterListener ("grid", this);
        fillTiles();
    }
    ~MultiplePanel() override { st.removeParameterListener ("grid", this); }

private:
    GridTile cur() { const ScopedLock l (p.textLock); const int i = jlimit (0, 35, tile->getSelectedItemIndex()); return p.tiles[(size_t) i]; }
    void edit (std::function<void (GridTile&)> fn) { const ScopedLock l (p.textLock); const int i = jlimit (0, 35, tile->getSelectedItemIndex()); fn (p.tiles[(size_t) i]); }
    void fillTiles()
    {
        static const int n[] = { 0, 2, 3, 3, 4, 9, 16, 36 };
        const int count = jmax (1, n[jlimit (0, 7, roundToInt (st.getRawParameterValue ("grid")->load()))]);
        const int sel = jmax (0, tile->getSelectedItemIndex());
        tile->clear (dontSendNotification);
        for (int i = 0; i < count; ++i) tile->addItem ("Tile " + String (i + 1), i + 1);
        tile->setSelectedItemIndex (jmin (sel, count - 1), dontSendNotification);
        show();
    }
    void fillStyles()
    {
        const auto t = cur();
        style->clear (dontSendNotification);
        for (int v = 0; v < 8; ++v) style->addItem (styleName (t.room, v), v + 1);
        style->setSelectedItemIndex (t.style, dontSendNotification);
    }
    void show()
    {
        const auto t = cur();
        room->setSelectedItemIndex (t.room, dontSendNotification);
        fillStyles();
        for (auto* c : owned) if (dynamic_cast<ColourBox*> (c)) c->repaint();
    }
    void shuffle()
    {
        Random r;
        { const ScopedLock l (p.textLock); for (auto& t : p.tiles) { t.room = r.nextInt (NumRooms - 1); t.style = r.nextInt (8); t.colA = r.nextInt (kPaletteSize); t.colB = r.nextInt (kPaletteSize); } }
        if (auto* prm = st.getParameter ("gridLink")) prm->setValueNotifyingHost (0.0f);
        show();
    }
    void parameterChanged (const String&, float) override { MessageManager::callAsync ([sp = SafePointer<MultiplePanel> (this)] { if (sp) sp->fillTiles(); }); }
    ComboBox *tile, *room, *style;
};

// ---------------------------------------------------------------- PERFORM
class PerformPanel : public Panel, public ListBoxModel
{
public:
    PerformPanel (CntntProcessor& proc, Hooks& h) : Panel (proc, h)
    {
        heading ("Perform", false);
        note ("A setlist for shows: each song gets its look. Press 1 to 9 to jump to a song.", 2);
        list = &own<ListBox> ("Setlist", this);
        list->setRowHeight (28);
        list->setColour (ListBox::outlineColourId, col::line); list->setOutlineThickness (1);
        fullRow ({ { list, 0 } }, 170);
        fullRow ({ { &button ("Add songs", [this] { hooks.addSong(); }), 0 }, { &button ("Remove", [this] { hooks.removeSong(); }), 0 } });
        look = &own<ComboBox>();
        for (int i = 0; i < p.getNumPrograms(); ++i) look->addItem (p.getProgramName (i), i + 1);
        look->onChange = [this]
        {
            const int r = list->getSelectedRow();
            if (isPositiveAndBelow (r, (int) p.setlist.size())) { p.setlist[(size_t) r].factory = look->getSelectedItemIndex(); p.setlist[(size_t) r].userPreset = File(); list->repaint(); }
        };
        row ("Look", { { look, 0 } });
        fullRow ({ { &button ("Use the current look (save it)", [this] { useCurrent(); }), 0 } });
        heading ("Auto");
        auto& ac = own<ToggleButton> ("Change look on its own"); autoCycle = &ac;
        row ("", { { &ac, 0 } });
        every = &own<ComboBox>(); every->addItemList ({ "Every 4 bars", "Every 8 bars", "Every 16 bars", "Every 32 bars" }, 1); every->setSelectedItemIndex (1);
        row ("", { { every, 0 } });
        heading ("Keys");
        note ("1 to 9: setlist song.  Space: play / stop the clip.  Left / Right: previous / next look.  Up / Down: style.  C: cycle colours.  S: strobe while held.  I: invert flash.  H: hide controls.  F: full screen (app).  Esc: show controls.", 7);
    }
    bool autoOn() const { return autoCycle->getToggleState(); }
    int autoBars() const { static const int b[] = { 4, 8, 16, 32 }; return b[jlimit (0, 3, every->getSelectedItemIndex())]; }
    void refresh() { list->updateContent(); list->repaint(); }
    int selected() const { return list->getSelectedRow(); }

private:
    int getNumRows() override { return (int) p.setlist.size(); }
    void paintListBoxItem (int r, Graphics& g, int w, int h, bool sel) override
    {
        if (! isPositiveAndBelow (r, (int) p.setlist.size())) return;
        const auto& it = p.setlist[(size_t) r];
        g.fillAll (sel ? col::royal : (r == p.setIndex ? col::raised : col::panel));
        g.setColour (col::white); g.setFont (Fonts::get().b (14.0f));
        g.drawText (String (r + 1), 8, 0, 20, h, Justification::centredLeft);
        g.setFont (Fonts::get().r (14.0f));
        g.drawText (it.song.getFileNameWithoutExtension(), 30, 0, w - 140, h, Justification::centredLeft, true);
        g.setColour (col::chrome); g.setFont (Fonts::get().r (12.0f));
        g.drawText (it.userPreset.existsAsFile() ? it.userPreset.getFileNameWithoutExtension() : p.getProgramName (it.factory), w - 108, 0, 100, h, Justification::centredRight, true);
    }
    void selectedRowsChanged (int r) override
    {
        if (isPositiveAndBelow (r, (int) p.setlist.size())) look->setSelectedItemIndex (p.setlist[(size_t) r].factory, dontSendNotification);
    }
    void listBoxItemDoubleClicked (int r, const MouseEvent&) override { p.goToSetItem (r); list->repaint(); }
    void useCurrent()
    {
        const int r = list->getSelectedRow();
        if (! isPositiveAndBelow (r, (int) p.setlist.size())) return;
        const String name = "Set " + String (r + 1) + " " + p.setlist[(size_t) r].song.getFileNameWithoutExtension();
        p.saveUserPreset (name);
        p.setlist[(size_t) r].userPreset = p.userPresetFolder().getChildFile (File::createLegalFileName (name) + ".cntnt");
        list->repaint();
    }
    ListBox* list; ComboBox *look, *every; ToggleButton* autoCycle;
};
} // namespace cntnt::ui
