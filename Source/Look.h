// CNTNT look: black, royal blue, chrome, white. Heros (the brand's grotesque) everywhere.
#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "BinaryData.h"
#include "VisualState.h"

namespace cntnt::ui
{
using namespace juce;

namespace col
{
    const Colour black { 0xff000000 }, panel { 0xff0b0c10 }, raised { 0xff17181d }, line { 0xff2b2e36 },
                 royal { 0xff1d31cf }, royalDeep { 0xff0a1a8f }, periwinkle { 0xff8ea2ff },
                 chrome { 0xffc9cdd6 }, white { 0xffffffff }, dim { 0xff8b8f99 }, chip { 0xffececec }, rec { 0xffff3b3b };
}

struct Fonts
{
    Typeface::Ptr bold = Typeface::createSystemTypefaceFor (BinaryData::HerosBold_ttf, BinaryData::HerosBold_ttfSize);
    Typeface::Ptr reg  = Typeface::createSystemTypefaceFor (BinaryData::HerosRegular_ttf, BinaryData::HerosRegular_ttfSize);
    Font b (float h) const { return Font (FontOptions (bold).withHeight (h)); }
    Font r (float h) const { return Font (FontOptions (reg).withHeight (h)); }
    static Fonts& get() { static Fonts f; return f; }
};

class Look : public LookAndFeel_V4
{
public:
    Look()
    {
        knob = ImageFileFormat::loadFrom (BinaryData::knob_chrome_png, BinaryData::knob_chrome_pngSize);
        setColour (ResizableWindow::backgroundColourId, col::black);
        setColour (Label::textColourId, col::white);
        setColour (TextEditor::backgroundColourId, col::raised);
        setColour (TextEditor::textColourId, col::white);
        setColour (TextEditor::outlineColourId, col::line);
        setColour (TextEditor::focusedOutlineColourId, col::royal);
        setColour (TextEditor::highlightColourId, col::royal);
        setColour (CaretComponent::caretColourId, col::white);
        setColour (ComboBox::backgroundColourId, col::raised);
        setColour (ComboBox::textColourId, col::white);
        setColour (ComboBox::outlineColourId, col::raised);
        setColour (ComboBox::arrowColourId, col::chrome);
        setColour (PopupMenu::backgroundColourId, col::raised);
        setColour (PopupMenu::textColourId, col::white);
        setColour (PopupMenu::highlightedBackgroundColourId, col::royal);
        setColour (PopupMenu::highlightedTextColourId, col::white);
        setColour (TextButton::buttonColourId, col::raised);
        setColour (TextButton::buttonOnColourId, col::royal);
        setColour (TextButton::textColourOffId, col::white);
        setColour (TextButton::textColourOnId, col::white);
        setColour (ToggleButton::textColourId, col::white);
        setColour (ToggleButton::tickColourId, col::white);
        setColour (Slider::thumbColourId, col::periwinkle);
        setColour (Slider::trackColourId, col::royal);
        setColour (Slider::backgroundColourId, col::line);
        setColour (Slider::textBoxTextColourId, col::chrome);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (ScrollBar::thumbColourId, col::line);
        setColour (ListBox::backgroundColourId, col::panel);
        setColour (TooltipWindow::backgroundColourId, col::white);
        setColour (TooltipWindow::textColourId, col::black);
        setColour (AlertWindow::backgroundColourId, col::panel);
        setColour (AlertWindow::textColourId, col::white);
    }

    Typeface::Ptr getTypefaceForFont (const Font& f) override
    {
        return f.isBold() ? Fonts::get().bold : Fonts::get().reg;
    }
    Font getTextButtonFont (TextButton&, int h) override { return Fonts::get().b (jlimit (13.0f, 16.0f, h * 0.42f)); }
    Font getComboBoxFont (ComboBox&) override { return Fonts::get().r (14.0f); }
    Font getPopupMenuFont() override { return Fonts::get().r (15.0f); }
    Font getLabelFont (Label& l) override { return l.getFont().getTypefaceName() == "<Sans-Serif>" ? Fonts::get().r (14.0f) : l.getFont(); }

    void drawButtonBackground (Graphics& g, Button& b, const Colour& bg, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat();
        Colour c = b.getToggleState() ? b.findColour (TextButton::buttonOnColourId) : bg;
        if (down) c = c.brighter (0.15f); else if (over) c = c.brighter (0.08f);
        if (! b.isEnabled()) c = c.withMultipliedAlpha (0.4f);
        g.setColour (c);
        g.fillRect (r);   // square corners: the brand has none
    }
    void drawButtonText (Graphics& g, TextButton& b, bool, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (b.findColour (b.getToggleState() ? TextButton::textColourOnId : TextButton::textColourOffId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), Justification::centred, 1);
    }

    void drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool) override
    {
        // a switch: royal when on
        auto r = b.getLocalBounds().toFloat();
        auto sw = r.removeFromRight (40).withSizeKeepingCentre (36, 18);
        g.setColour (b.getToggleState() ? col::royal : col::line.brighter (over ? 0.15f : 0.0f));
        g.fillRoundedRectangle (sw, 9);
        g.setColour (col::white);
        const float x = b.getToggleState() ? sw.getRight() - 16 : sw.getX() + 2;
        g.fillEllipse (x, sw.getY() + 2, 14, 14);
        g.setColour (b.findColour (ToggleButton::textColourId));
        g.setFont (Fonts::get().r (14.0f));
        g.drawFittedText (b.getButtonText(), r.toNearestInt(), Justification::centredLeft, 1);
    }

    void drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box) override
    {
        g.setColour (box.findColour (ComboBox::backgroundColourId).brighter (box.isMouseOver (true) ? 0.06f : 0.0f));
        g.fillRect (0, 0, w, h);
        Path p; const float cx = w - 14.0f, cy = h * 0.5f;
        p.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
        g.setColour (col::chrome); g.fillPath (p);
    }
    void positionComboBoxText (ComboBox& box, Label& label) override
    {
        label.setBounds (4, 0, box.getWidth() - 26, box.getHeight());
        label.setFont (getComboBoxFont (box));
    }

    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s) override
    {
        const float cy = y + h * 0.5f;
        g.setColour (col::line); g.fillRoundedRectangle ((float) x, cy - 2, (float) w, 4, 2);
        g.setColour (s.isEnabled() ? col::royal : col::line.brighter()); g.fillRoundedRectangle ((float) x, cy - 2, pos - x, 4, 2);
        g.setColour (col::periwinkle); g.fillEllipse (pos - 7, cy - 7, 14, 14);
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override
    {
        auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4);
        const float d = jmin (r.getWidth(), r.getHeight());
        r = r.withSizeKeepingCentre (d, d);
        const float ang = a0 + pos * (a1 - a0);
        // royal arc, then the chrome knob turned to the value
        Path bg, arc;
        bg.addCentredArc (r.getCentreX(), r.getCentreY(), d * 0.5f - 2, d * 0.5f - 2, 0, a0, a1, true);
        arc.addCentredArc (r.getCentreX(), r.getCentreY(), d * 0.5f - 2, d * 0.5f - 2, 0, a0, ang, true);
        g.setColour (col::line); g.strokePath (bg, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (col::royal.brighter (0.3f)); g.strokePath (arc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
        auto kr = r.reduced (d * 0.12f);
        if (knob.isValid())
        {
            Graphics::ScopedSaveState ss (g);
            g.addTransform (AffineTransform::rotation (ang, kr.getCentreX(), kr.getCentreY()));
            g.drawImage (knob, kr, RectanglePlacement::centred);
        }
        else { g.setColour (col::chrome); g.fillEllipse (kr); }
    }

    Image knob;
};

// a square colour swatch; click opens the full palette. Bound to a parameter, or to get/set functions.
class ColourBox : public Component, private AudioProcessorValueTreeState::Listener
{
public:
    ColourBox (AudioProcessorValueTreeState& s, const String& paramId) : st (&s), id (paramId)
    {
        getter = [this] { return roundToInt (st->getRawParameterValue (id)->load()); };
        setter = [this] (int i) { if (auto* p = st->getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); p->endChangeGesture(); } };
        st->addParameterListener (id, this);
        setRepaintsOnMouseActivity (true);
    }
    ColourBox (std::function<int()> g, std::function<void (int)> s) : getter (std::move (g)), setter (std::move (s)) { setRepaintsOnMouseActivity (true); }
    ~ColourBox() override { if (st) st->removeParameterListener (id, this); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (paletteColour (getter()));
        g.fillRect (r.reduced (1));
        g.setColour (isMouseOver() ? col::white : col::line);
        g.drawRect (r, 1.0f);
    }
    void mouseUp (const MouseEvent&) override
    {
        auto& box = CallOutBox::launchAsynchronously (std::make_unique<Grid> (*this), getScreenBounds(), nullptr);
        box.setLookAndFeel (&getLookAndFeel());
    }
    void set (int i) { setter (i); repaint(); }

private:
    struct Grid : public Component
    {
        explicit Grid (ColourBox& o) : owner (o) { setSize (21 * 14 + 8, 21 * 14 + 8 + 22); }
        void paint (Graphics& g) override
        {
            g.setColour (col::chrome); g.setFont (Fonts::get().r (12.0f));
            g.drawText ("Brand colours first, then the full palette", 4, 0, getWidth() - 8, 20, Justification::centredLeft);
            for (int i = 0; i < kPaletteSize; ++i)
            {
                auto r = cell (i);
                g.setColour (paletteColour (i)); g.fillRect (r.reduced (1));
                if (i == hover) { g.setColour (col::white); g.drawRect (r, 1); }
            }
        }
        Rectangle<int> cell (int i) const { return { 4 + (i % 21) * 14, 26 + (i / 21) * 14, 14, 14 }; }
        int at (Point<int> p) const { const int cx = (p.x - 4) / 14, cy = (p.y - 26) / 14; return (p.x >= 4 && p.y >= 26 && cx < 21 && cy < 21) ? cy * 21 + cx : -1; }
        void mouseMove (const MouseEvent& e) override { hover = at (e.getPosition()); repaint(); }
        void mouseUp (const MouseEvent& e) override
        {
            const int i = at (e.getPosition());
            if (i >= 0 && i < kPaletteSize) { owner.set (i); if (auto* box = findParentComponentOfClass<CallOutBox>()) box->dismiss(); }
        }
        ColourBox& owner; int hover = -1;
    };
    void parameterChanged (const String&, float) override { MessageManager::callAsync ([sp = SafePointer<ColourBox> (this)] { if (sp) sp->repaint(); }); }
    AudioProcessorValueTreeState* st = nullptr; String id;
    std::function<int()> getter; std::function<void (int)> setter;
};
} // namespace cntnt::ui
