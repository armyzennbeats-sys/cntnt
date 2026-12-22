// Everything that decides one frame's look, besides the music: built from the parameters each frame.
#pragma once
#include <juce_graphics/juce_graphics.h>
#include "Dancers.h"
#include <vector>

namespace cntnt
{
// ROOM modes (each has 8 styles)
enum Room { RoomBlue, RoomScope, RoomMeter, RoomChrome, RoomSpace, RoomPlasma, RoomLava, RoomCode, RoomPixel, RoomTV, RoomWash, RoomPicture, NumRooms };
inline const char* roomName (int r)
{
    static const char* n[] = { "Blue Room", "Scope", "Meter", "Chrome", "Space", "Plasma", "Lava", "Code", "Pixel", "TV", "Wash", "Picture" };
    return r >= 0 && r < NumRooms ? n[r] : "";
}
inline const char* styleName (int room, int v)
{
    static const char* s[NumRooms][8] = {
        { "Classic", "Small tiles", "Wide", "Snare tiles", "Bar sweep", "Spectrum tiles", "Two-tone", "Breathing" },
        { "Line", "Mirror", "Ring", "Ring + bars", "XY stereo", "Spiral", "Stack", "Dots" },
        { "Bars", "Mirror bars", "LED", "Radial", "Mountains", "Dot matrix", "Bloom", "Living wordmark" },
        { "Single", "Cluster", "Swarm", "Torus", "Liquid", "In the room", "On black", "Gradient" },
        { "Stars", "Warp", "Tunnel", "Box tunnel", "Galaxy", "Strobe field", "Your image", "Nebula" },
        { "Plasma", "Bands", "Beams", "Ribbons", "Rings", "Liquid", "Ripples", "Aurora" },
        { "6 blobs", "7 blobs", "8 blobs", "9 blobs", "Outline", "Outline +", "Outline ++", "Big lamp" },
        { "Rain", "Dense", "Big", "Flicker", "Spectrum", "Your image", "Tinted", "Mono" },
        { "Plasma", "Bars", "Your image", "Invaders", "Hit plasma", "Hit bars", "Hit image", "Hit invaders" },
        { "Snow", "Roll", "Your image", "Colour bars", "Signal", "Bands", "Mono image", "Vertical hold" },
        { "Pulse", "Gradient", "Beat swap", "Kick flash", "Glow", "Four zones", "Wave", "Bar swap" },
        { "Pulse", "Wobble", "Slice", "Kaleidoscope", "RGB split", "Breathe", "Duotone", "Echo" } };
    return room >= 0 && room < NumRooms && v >= 0 && v < 8 ? s[room][v] : "";
}

// 441 colours (like a 21 x 21 swatch board): brand swatches first, then hues x lightness, then greys
inline juce::Colour paletteColour (int i)
{
    static const juce::uint32 brand[] = { 0xff1d31cf, 0xff000000, 0xffc9cdd6, 0xffffffff, 0xff8ea2ff, 0xff2b2e36, 0xff0a1a8f };
    const int nb = (int) (sizeof (brand) / sizeof (brand[0]));
    if (i < nb) return juce::Colour (brand[i]);
    i -= nb;
    const int hues = 24, levels = 17;
    if (i < hues * levels)
    {
        const float h = (float) (i % hues) / hues, l = 0.12f + 0.76f * (float) (i / hues) / (levels - 1);
        return juce::Colour::fromHSL (h, 0.85f, l, 1.0f);
    }
    i -= hues * levels;
    const int greys = 441 - nb - hues * levels;
    return juce::Colour::greyLevel ((float) juce::jlimit (0, greys - 1, i) / (float) juce::jmax (1, greys - 1));
}
constexpr int kPaletteSize = 441;

struct FxState
{
    float tex = 0, dither = 0, glass = 0, track = 0, chroma = 0;
    int texStyle = 0, ditherStyle = 0, glassStyle = 0, trackStyle = 0;
    float strobe = 0, invert = 0;
};

enum BodyMode { BodyNone, BodyDancers, BodyImage, BodyCamera, BodyVideo };

struct TypeLine { juce::String text; };

struct TypeState
{
    bool on = true;
    juce::StringArray lines;     // the boxes
    int index = 0;               // which line shows
    int anim = 0;                // 0 pulse, 1 glitch, 2 typewriter, 3 slam, 4 slide, 5 none
    int style = 0;               // 0 bold white, 1 outline, 2 tag box, 3 chrome, 4 royal block, 5 lower third
    int position = 1;            // 0 top, 1 middle, 2 bottom (always inside the safe zone)
    float size = 0.5f;           // 0..1
    juce::Colour colour { 0xffffffff }, boxColour { 0xff1d31cf };
    juce::String fontName;       // empty = the brand font
    juce::Typeface::Ptr customFace;
    float lineAge = 0;           // seconds since the line changed (for animations)
};

struct TagPart { bool on = true; juce::String label; int value = 1; };  // value: 0 none, 1 dB, 2 bpm

struct TagState
{
    bool on = true;
    std::array<TagPart, 5> parts;   // vox, bass, kick, hats, snare
    int style = 0;                  // 0 brand white frame, 1 corner brackets, 2 glow, 3 system, 4 terminal
    TagState()
    {
        const char* names[] = { "Vox", "Bass", "Kick", "Hats", "Snare" };
        for (int i = 0; i < 5; ++i) { parts[(size_t) i].label = names[i]; parts[(size_t) i].value = (i == 2 ? 2 : 1); }
    }
};

struct TileState { int room = 0, variant = 0; juce::Colour a { 0xff1d31cf }, b { 0xffc9cdd6 }, c { 0xff8ea2ff }; };

struct SafeGuide { bool show = false, draw = false; float top = 0, bottom = 0, left = 0, right = 0, railW = 0, railFromBottom = 0; };

struct VisualState
{
    int room = RoomBlue, variant = 0;
    float intensity = 0.6f, param = 0.5f;
    juce::Colour colA { 0xff1d31cf }, colB { 0xffc9cdd6 }, colC { 0xff8ea2ff };
    int body = BodyDancers;
    Dance dance;
    float mediaX = 0, mediaY = 0, mediaScale = 0.9f, mediaPulse = 0.3f;
    int mediaKey = 0; float mediaKeyAmt = 0.5f; int mediaFit = 0; bool mediaMirror = false;
    FxState fx;
    TypeState type;
    TagState tags;
    SafeGuide guide;
    int gridCols = 0, gridRows = 0;        // MULTIPLE mode: 0 = off
    std::vector<TileState> tiles;          // one per cell, row by row
    float seed = 0;
};
} // namespace cntnt
