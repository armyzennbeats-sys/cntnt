// CNTNT factory presets. Each sets the look (room, style, colours, body, type, tags, FX);
// text, images and the clip are left alone.
#pragma once
#include <vector>
#include <utility>

namespace cntnt
{
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

inline const std::vector<Preset>& factoryPresets()
{
    // colour indices: 0 royal, 1 black, 2 chrome, 3 white, 4 soft blue, 5 graphite, 6 deep blue
    static const std::vector<Preset> p = {
        { "Blue room 04 (default)", { { "room", 0 }, { "style", 0 }, { "body", 1 }, { "dancers", 1 }, { "dance", 0 }, { "colA", 0 }, { "colB", 2 }, { "colC", 4 },
                                      { "tagsOn", 1 }, { "tagStyle", 0 }, { "typeOn", 1 }, { "tStyle", 0 }, { "anim", 3 }, { "texAmt", 0 }, { "ditAmt", 0 }, { "glassAmt", 0 }, { "trackAmt", 0 }, { "chroma", 0 }, { "strobe", 0 }, { "grid", 0 } } },
        { "Night drive", { { "room", 0 }, { "style", 4 }, { "body", 1 }, { "dancers", 1 }, { "dance", 2 }, { "colA", 6 }, { "colB", 2 }, { "colC", 4 }, { "tagsOn", 1 }, { "tStyle", 3 }, { "anim", 3 }, { "texAmt", 25 }, { "texStyle", 1 }, { "chroma", 20 } } },
        { "Solo dancer", { { "room", 0 }, { "style", 5 }, { "body", 1 }, { "dancers", 0 }, { "dance", 3 }, { "tagsOn", 1 }, { "tagStyle", 1 }, { "tStyle", 2 }, { "anim", 0 } } },
        { "Chrome drop", { { "room", 3 }, { "style", 5 }, { "body", 0 }, { "tagsOn", 0 }, { "tStyle", 3 }, { "anim", 3 }, { "strobe", 1 }, { "glassAmt", 30 }, { "glassStyle", 0 }, { "glassMod", 1 } } },
        { "Living wordmark", { { "room", 2 }, { "style", 7 }, { "body", 0 }, { "colA", 1 }, { "colB", 0 }, { "colC", 2 }, { "tagsOn", 0 }, { "typeOn", 1 }, { "tStyle", 0 }, { "tPos", 0 } } },
        { "Meter bars", { { "room", 2 }, { "style", 0 }, { "body", 0 }, { "colA", 1 }, { "colB", 0 }, { "colC", 4 }, { "tagsOn", 1 }, { "tagStyle", 3 }, { "tPos", 2 } } },
        { "Scope glow", { { "room", 1 }, { "style", 3 }, { "body", 0 }, { "knob", 70 }, { "colA", 0 }, { "colB", 3 }, { "colC", 4 }, { "tagsOn", 0 }, { "texAmt", 30 }, { "texStyle", 2 } } },
        { "Stereo XY", { { "room", 1 }, { "style", 4 }, { "body", 0 }, { "colB", 3 }, { "tagsOn", 0 }, { "typeOn", 0 } } },
        { "Warp speed", { { "room", 4 }, { "style", 1 }, { "body", 0 }, { "knob", 70 }, { "tagsOn", 0 }, { "strobe", 1 }, { "tStyle", 0 } } },
        { "Tunnel vision", { { "room", 4 }, { "style", 2 }, { "body", 1 }, { "dancers", 0 }, { "tagsOn", 1 }, { "chroma", 40 }, { "chromaMod", 1 } } },
        { "Liquid royal", { { "room", 5 }, { "style", 5 }, { "body", 0 }, { "tagsOn", 0 }, { "tStyle", 4 } } },
        { "Aurora", { { "room", 5 }, { "style", 7 }, { "body", 1 }, { "dance", 5 }, { "tagsOn", 0 }, { "tStyle", 1 } } },
        { "Lava lamp", { { "room", 6 }, { "style", 7 }, { "body", 0 }, { "knob", 30 }, { "tagsOn", 0 }, { "typeOn", 0 } } },
        { "Code rain", { { "room", 7 }, { "style", 0 }, { "body", 0 }, { "colA", 6 }, { "colB", 3 }, { "tagsOn", 1 }, { "tagStyle", 4 }, { "tStyle", 2 }, { "anim", 2 } } },
        { "8-bit", { { "room", 8 }, { "style", 4 }, { "body", 0 }, { "tagsOn", 0 }, { "ditAmt", 0 }, { "tStyle", 4 } } },
        { "Late night TV", { { "room", 9 }, { "style", 1 }, { "body", 1 }, { "texAmt", 60 }, { "texStyle", 2 }, { "tagsOn", 0 }, { "invert", 1 } } },
        { "Flash wash", { { "room", 10 }, { "style", 3 }, { "body", 1 }, { "dancers", 1 }, { "tagsOn", 1 }, { "strobe", 1 }, { "tStyle", 4 } } },
        { "Cover art pulse", { { "room", 11 }, { "style", 0 }, { "body", 0 }, { "tagsOn", 0 }, { "tStyle", 5 }, { "tPos", 2 }, { "anim", 5 } } },
        { "Cover art glitch", { { "room", 11 }, { "style", 2 }, { "body", 0 }, { "tagsOn", 0 }, { "chroma", 50 }, { "chromaMod", 1 }, { "texAmt", 30 }, { "texStyle", 0 } } },
        { "Kaleido cover", { { "room", 11 }, { "style", 3 }, { "body", 0 }, { "tagsOn", 0 }, { "glassAmt", 40 }, { "glassStyle", 3 } } },
        { "Dither dream", { { "room", 0 }, { "style", 0 }, { "body", 1 }, { "ditAmt", 70 }, { "ditStyle", 0 }, { "ditMod", 1 }, { "tagsOn", 0 } } },
        { "Hex dancers", { { "room", 0 }, { "style", 3 }, { "body", 1 }, { "ditAmt", 60 }, { "ditStyle", 3 }, { "tagsOn", 1 } } },
        { "Glass room", { { "room", 0 }, { "style", 1 }, { "body", 1 }, { "glassAmt", 50 }, { "glassStyle", 5 }, { "glassMod", 1 } } },
        { "Tracked", { { "room", 0 }, { "style", 0 }, { "body", 1 }, { "trackAmt", 60 }, { "trackStyle", 3 }, { "tagsOn", 0 } } },
        { "Camera tags", { { "room", 10 }, { "style", 1 }, { "body", 3 }, { "tagsOn", 1 }, { "tagStyle", 0 }, { "mFill", 1 }, { "tStyle", 0 } } },
        { "Camera in the room", { { "room", 0 }, { "style", 0 }, { "body", 3 }, { "mKey", 3 }, { "mKeyAmt", 50 }, { "tagsOn", 1 } } },
        { "Video + CRT", { { "room", 9 }, { "style", 0 }, { "body", 4 }, { "mFill", 1 }, { "texAmt", 60 }, { "texStyle", 2 }, { "tagsOn", 1 } } },
        { "Grid 2x2", { { "grid", 4 }, { "body", 0 }, { "tagsOn", 0 }, { "typeOn", 1 }, { "tStyle", 4 } } },
        { "Grid 3x3 party", { { "grid", 5 }, { "body", 1 }, { "dancers", 1 }, { "cycStyle", 1 }, { "cycEvery", 2 }, { "tagsOn", 0 } } },
        { "Beat cycle", { { "room", 2 }, { "cycStyle", 1 }, { "cycColour", 1 }, { "cycEvery", 1 }, { "body", 0 }, { "tagsOn", 0 } } },
    };
    return p;
}
} // namespace cntnt
