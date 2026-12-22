// CNTNT parameters (all automatable from the DAW) and the one function that turns
// parameters + music into a frame's VisualState, used by both the preview and the export.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "VisualState.h"
#include "Platforms.h"

namespace cntnt
{
using APVTS = juce::AudioProcessorValueTreeState;

namespace choices
{
    inline const juce::StringArray rooms { "Blue Room", "Scope", "Meter", "Chrome", "Space", "Plasma", "Lava", "Code", "Pixel", "TV", "Wash", "Picture" };
    inline const juce::StringArray cycleEvery { "Every beat", "2 beats", "Every bar", "2 bars", "4 bars" };
    inline const juce::StringArray body { "None", "Dancers", "Image", "Camera", "Video" };
    inline const juce::StringArray dancers { "One", "Two" };
    inline const juce::StringArray dance { "Groove", "Bounce", "Two-step", "Hype", "Kick-step", "Sway" };
    inline const juce::StringArray key { "None", "Remove dark", "Remove blue", "Remove green", "Remove light" };
    inline const juce::StringArray lineAuto { "Manual", "Every beat", "2 beats", "Every bar", "2 bars", "4 bars" };
    inline const juce::StringArray anim { "Pulse", "Glitch", "Typewriter", "Slam", "Slide", "Still" };
    inline const juce::StringArray tStyle { "Bold", "Outline", "Tag", "Chrome", "Royal block", "Lower third" };
    inline const juce::StringArray tPos { "Top", "Middle", "Bottom" };
    inline const juce::StringArray tagStyle { "Frame", "Brackets", "Glow", "System", "Terminal" };
    inline const juce::StringArray texStyle { "Noise", "Grain", "CRT", "Thresh" };
    inline const juce::StringArray ditStyle { "Symbol", "Star", "Flower", "Hex" };
    inline const juce::StringArray glassStyle { "Ball", "2x2", "Full", "Flower", "Cross", "Burst" };
    inline const juce::StringArray trackStyle { "Basic", "System", "Bracket", "Glow", "Terminal" };
    inline const juce::StringArray strobe { "Off", "On the kick", "Every beat", "On the snare" };
    inline const juce::StringArray invert { "Off", "On the snare", "Every bar" };
    inline const juce::StringArray source { "Live", "Clip" };
    inline const juce::StringArray grid { "Off", "2 across", "3 across", "3 stacked", "2 x 2", "3 x 3", "4 x 4", "6 x 6" };
}

inline APVTS::ParameterLayout createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto ch = [&] (const char* id, const char* name, const StringArray& c, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def)); };
    auto in = [&] (const char* id, const char* name, int lo, int hi, int def) { p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };
    auto bl = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto pc = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));
    };
    auto fl = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f), def,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([unit] (float v, int) { return String (v, 1) + unit; })));
    };

    // ROOM
    ch ("room", "Room", choices::rooms, 0);
    in ("style", "Style", 0, 7, 0);
    fl ("input", "Input", -20.0f, 20.0f, 0.0f, " dB");
    pc ("intensity", "Intensity", 60.0f);
    pc ("knob", "Mode knob", 50.0f);
    in ("colA", "Colour A", 0, kPaletteSize - 1, 0);
    in ("colB", "Colour B", 0, kPaletteSize - 1, 2);
    in ("colC", "Colour C", 0, kPaletteSize - 1, 4);
    bl ("cycStyle", "Cycle styles", false);
    bl ("cycColour", "Cycle colours", false);
    ch ("cycEvery", "Cycle every", choices::cycleEvery, 2);
    // BODY
    ch ("body", "Body", choices::body, 1);
    ch ("dancers", "Dancers", choices::dancers, 1);
    ch ("dance", "Dance", choices::dance, 0);
    pc ("energy", "Dance energy", 80.0f);
    fl ("mScale", "Body size", 0.2f, 2.0f, 0.9f, "x");
    fl ("mX", "Body X", -1.0f, 1.0f, 0.0f, "");
    fl ("mY", "Body Y", -1.0f, 1.0f, 0.0f, "");
    pc ("mPulse", "Body pulse", 40.0f);
    ch ("mKey", "Key out", choices::key, 0);
    pc ("mKeyAmt", "Key amount", 50.0f);
    bl ("mFill", "Fill frame", false);
    bl ("mMirror", "Mirror", true);
    // TYPE
    bl ("typeOn", "Type", true);
    in ("line", "Text line", 0, 63, 0);
    ch ("lineAuto", "Line change", choices::lineAuto, 3);
    ch ("anim", "Text animation", choices::anim, 3);
    ch ("tStyle", "Text style", choices::tStyle, 0);
    bl ("cycTStyle", "Cycle text styles", false);
    ch ("tPos", "Text position", choices::tPos, 0);
    pc ("tSize", "Text size", 50.0f);
    in ("tColour", "Text colour", 0, kPaletteSize - 1, 3);
    in ("tBox", "Box colour", 0, kPaletteSize - 1, 0);
    // TAGS
    bl ("tagsOn", "Tags", true);
    ch ("tagStyle", "Tag style", choices::tagStyle, 0);
    bl ("tagVox", "Tag: vox", true); bl ("tagBass", "Tag: bass", true); bl ("tagKick", "Tag: kick", true);
    bl ("tagHats", "Tag: hats", true); bl ("tagSnare", "Tag: snare", true);
    // FX
    pc ("texAmt", "Texture", 0.0f);  ch ("texStyle", "Texture type", choices::texStyle, 1);  bl ("texMod", "Texture mod", false);
    pc ("ditAmt", "Dither", 0.0f);   ch ("ditStyle", "Dither type", choices::ditStyle, 0);   bl ("ditMod", "Dither mod", false);
    pc ("glassAmt", "Glass", 0.0f);  ch ("glassStyle", "Glass type", choices::glassStyle, 0); bl ("glassMod", "Glass mod", false);
    pc ("trackAmt", "Track", 0.0f);  ch ("trackStyle", "Track type", choices::trackStyle, 0); bl ("trackMod", "Track mod", false);
    pc ("chroma", "Chroma", 0.0f);   bl ("chromaMod", "Chroma mod", false);
    ch ("strobe", "Strobe", choices::strobe, 0);
    ch ("invert", "Invert", choices::invert, 0);
    bl ("fxLock", "Lock FX", false);
    // SOURCE / LAYOUT
    ch ("source", "Source", choices::source, 0);
    ch ("grid", "Multiple", choices::grid, 0);
    bl ("gridLink", "Link tiles", true);
    return { p.begin(), p.end() };
}

// the strings and media that aren't parameters (kept in the plug-in state)
struct TextContent
{
    juce::StringArray lines { "Night drive", "Tay Okafor", "Out Friday" };
    std::array<juce::String, 5> tagLabels { "Vox", "Bass", "Kick", "Hats", "Snare" };
    std::array<int, 5> tagValues { 1, 1, 2, 1, 1 };   // 0 none, 1 dB, 2 bpm
    juce::String fontName;
    juce::Typeface::Ptr customFace;
};

struct GridTile { int room = 0, style = 0, colA = 0, colB = 2; };

inline float pv (APVTS& s, const char* id) { return s.getRawParameterValue (id)->load(); }
inline int pi (APVTS& s, const char* id) { return juce::roundToInt (pv (s, id)); }
inline bool pb (APVTS& s, const char* id) { return pv (s, id) > 0.5f; }

// deterministic per-beat randomness (same in preview and export)
inline float beatRand (int beat, int salt) { return h01 ((float) beat * 12.9898f + (float) salt * 78.233f); }

inline VisualState buildVisualState (APVTS& s, const TextContent& text, const Features& f, double time)
{
    VisualState v;
    const int beat = f.beatIndex;
    const int everyBeats[] = { 1, 2, 4, 8, 16 };
    const int every = everyBeats[juce::jlimit (0, 4, pi (s, "cycEvery"))];
    const int step = beat >= 0 ? beat / every : (beat - every + 1) / every;

    v.room = juce::jlimit (0, NumRooms - 1, pi (s, "room"));
    v.variant = pi (s, "style");
    if (pb (s, "cycStyle")) v.variant = ((v.variant + step) % 8 + 8) % 8;
    v.intensity = pv (s, "intensity") / 100.0f;
    v.param = pv (s, "knob") / 100.0f;
    int ca = pi (s, "colA"), cb = pi (s, "colB"), cc = pi (s, "colC");
    if (pb (s, "cycColour"))
    {
        // walk through the palette in steps that stay distinct
        const int k = ((step % 21) + 21) % 21;
        ca = (ca + k * 21) % kPaletteSize; cb = (cb + k * 13) % kPaletteSize; cc = (cc + k * 17) % kPaletteSize;
    }
    v.colA = paletteColour (ca); v.colB = paletteColour (cb); v.colC = paletteColour (cc);

    v.body = pi (s, "body");
    v.dance.dancers = pi (s, "dancers") + 1;
    v.dance.style = pi (s, "dance");
    v.dance.energy = 0.3f + 0.9f * pv (s, "energy") / 100.0f;
    v.mediaScale = pv (s, "mScale"); v.mediaX = pv (s, "mX"); v.mediaY = pv (s, "mY");
    v.mediaPulse = pv (s, "mPulse") / 100.0f; v.mediaKey = pi (s, "mKey"); v.mediaKeyAmt = pv (s, "mKeyAmt") / 100.0f;
    v.mediaFit = pb (s, "mFill") ? 1 : 0; v.mediaMirror = pb (s, "mMirror");

    // TYPE
    v.type.on = pb (s, "typeOn");
    v.type.lines = text.lines;
    const int nLines = juce::jmax (1, text.lines.size());
    const int autoMode = pi (s, "lineAuto");
    const int lineEvery[] = { 0, 1, 2, 4, 8, 16 };
    if (autoMode == 0) { v.type.index = pi (s, "line") % nLines; v.type.lineAge = 10.0f; }
    else
    {
        const int e = lineEvery[autoMode];
        const int ls = beat >= 0 ? beat / e : (beat - e + 1) / e;
        v.type.index = ((pi (s, "line") + ls) % nLines + nLines) % nLines;
        v.type.lineAge = (float) (((beat - ls * e) + f.beatPhase) * 60.0 / juce::jmax (40.0f, f.bpm));
    }
    v.type.anim = pi (s, "anim");
    v.type.style = pi (s, "tStyle");
    if (pb (s, "cycTStyle")) v.type.style = ((v.type.style + step) % 6 + 6) % 6;
    v.type.position = pi (s, "tPos");
    v.type.size = pv (s, "tSize") / 100.0f;
    v.type.colour = paletteColour (pi (s, "tColour"));
    v.type.boxColour = paletteColour (pi (s, "tBox"));
    v.type.fontName = text.fontName; v.type.customFace = text.customFace;

    // TAGS
    v.tags.on = pb (s, "tagsOn");
    v.tags.style = pi (s, "tagStyle");
    const char* tagIds[] = { "tagVox", "tagBass", "tagKick", "tagHats", "tagSnare" };
    for (int i = 0; i < 5; ++i)
    {
        v.tags.parts[(size_t) i].on = pb (s, tagIds[i]);
        v.tags.parts[(size_t) i].label = text.tagLabels[(size_t) i];
        v.tags.parts[(size_t) i].value = text.tagValues[(size_t) i];
    }

    // FX, with MOD: on the beat the effect strobes and its amount jumps to a random level
    auto modded = [&] (const char* amt, const char* mod, int salt)
    {
        float a = pv (s, amt) / 100.0f;
        if (pb (s, mod)) a *= (f.beatPhase < 0.5f ? 1.0f : 0.0f) * (0.25f + 0.75f * beatRand (beat, salt));
        return a;
    };
    v.fx.tex = modded ("texAmt", "texMod", 1);       v.fx.texStyle = pi (s, "texStyle");
    v.fx.dither = modded ("ditAmt", "ditMod", 2);    v.fx.ditherStyle = pi (s, "ditStyle");
    v.fx.glass = modded ("glassAmt", "glassMod", 3); v.fx.glassStyle = pi (s, "glassStyle");
    v.fx.track = modded ("trackAmt", "trackMod", 4); v.fx.trackStyle = pi (s, "trackStyle");
    v.fx.chroma = modded ("chroma", "chromaMod", 5) * (0.4f + f.kick);
    switch (pi (s, "strobe"))
    {
        case 1: v.fx.strobe = f.kick > 0.8f ? (f.kick - 0.8f) * 4.0f : 0.0f; break;
        case 2: v.fx.strobe = f.beatPhase < 0.06f ? 0.9f : 0.0f; break;
        case 3: v.fx.strobe = f.snare > 0.8f ? (f.snare - 0.8f) * 4.0f : 0.0f; break;
        default: break;
    }
    switch (pi (s, "invert"))
    {
        case 1: v.fx.invert = f.snare > 0.7f ? 1.0f : 0.0f; break;
        case 2: v.fx.invert = (f.barPhase < 0.125f) ? 1.0f : 0.0f; break;
        default: break;
    }
    v.seed = (float) (time * 0.0);
    return v;
}
// MULTIPLE mode and the safe-zone guide, added on top of buildVisualState
inline void applyLayout (VisualState& v, APVTS& s, const std::vector<GridTile>& tiles, const SafeZone& safe, bool showGuide, int beat)
{
    static const int cols[] = { 0, 2, 3, 1, 2, 3, 4, 6 }, rows[] = { 0, 1, 1, 3, 2, 3, 4, 6 };
    const int g = juce::jlimit (0, 7, pi (s, "grid"));
    v.gridCols = cols[g]; v.gridRows = rows[g];
    v.tiles.clear();
    if (g > 0)
    {
        const bool link = pb (s, "gridLink");
        const int n = v.gridCols * v.gridRows;
        for (int i = 0; i < n; ++i)
        {
            TileState t;
            if (link || i >= (int) tiles.size())
            {
                // linked: every tile follows the main look; styles stagger so the wall isn't a copy-paste
                t.room = v.room; t.variant = (v.variant + (pb (s, "cycStyle") ? i : 0)) % 8;
                t.a = v.colA; t.b = v.colB; t.c = v.colC;
            }
            else
            {
                const auto& gt = tiles[(size_t) i];
                t.room = juce::jlimit (0, NumRooms - 1, gt.room); t.variant = gt.style % 8;
                if (pb (s, "cycStyle")) t.variant = ((t.variant + beat / 4) % 8 + 8) % 8;
                t.a = paletteColour (gt.colA); t.b = paletteColour (gt.colB); t.c = v.colC;
            }
            v.tiles.push_back (t);
        }
    }
    v.guide.show = true; v.guide.draw = showGuide;   // text always keeps inside; the yellow lines only when asked
    v.guide.top = safe.top; v.guide.bottom = safe.bottom; v.guide.left = safe.left; v.guide.right = safe.right;
    v.guide.railW = safe.railW; v.guide.railFromBottom = safe.railFromBottom;
}
} // namespace cntnt
