// Export presets per platform (see docs/RESEARCH.md for sources).
// Each preset decides the canvas size, frame rate, bitrate, length limits, the safe zone the
// TYPE layer and tags keep inside, and the page "Open upload page" goes to.
#pragma once
#include <vector>
#include <algorithm>
#include <string_view>

namespace cntnt
{
struct SafeZone
{
    float top = 0.05f, bottom = 0.05f, left = 0.05f, right = 0.05f;   // fractions of the frame kept clear
    float railW = 0.0f, railFromBottom = 0.0f;                         // the like/comment/share column on the right
};

struct Platform
{
    const char* id;
    const char* name;          // shown in the export list
    const char* app;           // TikTok, Instagram, YouTube, Other
    int width, height;
    int fps;                   // default; 60 offered where the platform takes it
    bool allows60;
    int videoKbps30, videoKbps60;
    int audioKbps;
    double maxSeconds;         // longest clip the platform takes in this placement
    double bestMin, bestMax;   // a sensible range for engagement (shown as a hint, never enforced)
    double maxFileMB;          // 0 = no practical limit; bitrate is lowered to stay under it
    SafeZone safe;
    const char* uploadUrl;
    const char* tip;
};

inline const std::vector<Platform>& platforms()
{
    static const std::vector<Platform> p = {
        { "tiktok", "TikTok", "TikTok", 1080, 1920, 30, true, 12000, 16000, 320, 600.0, 15, 60, 280.0,
          { 0.08f, 0.20f, 0.05f, 0.05f, 0.14f, 0.45f },
          "https://www.tiktok.com/tiktokstudio/upload",
          "9:16, 1080 x 1920. Kept under 280 MB so it uploads from an iPhone. Text stays clear of the caption, buttons and top bar." },
        { "reels", "Instagram Reel", "Instagram", 1080, 1920, 30, true, 10000, 14000, 320, 180.0, 7, 30, 0,
          { 0.14f, 0.35f, 0.06f, 0.06f, 0.14f, 0.40f },
          "https://www.instagram.com/",
          "9:16, 1080 x 1920, up to 3 minutes. Text stays in the middle so it also survives the 4:5 feed crop." },
        { "story", "Instagram Story", "Instagram", 1080, 1920, 30, false, 10000, 10000, 320, 60.0, 5, 15, 0,
          { 0.14f, 0.20f, 0.06f, 0.06f, 0.0f, 0.0f },
          "https://www.instagram.com/",
          "9:16, up to 60 seconds; Instagram splits it into 15-second slides." },
        { "feed", "Instagram Feed 4:5", "Instagram", 1080, 1350, 30, false, 10000, 10000, 320, 900.0, 7, 60, 0,
          { 0.06f, 0.06f, 0.06f, 0.06f, 0.0f, 0.0f },
          "https://www.instagram.com/",
          "4:5 portrait, 1080 x 1350: the shape that takes the most space in the feed." },
        { "shorts", "YouTube Short", "YouTube", 1080, 1920, 30, true, 10000, 15000, 384, 180.0, 15, 60, 0,
          { 0.10f, 0.25f, 0.06f, 0.06f, 0.15f, 0.45f },
          "https://studio.youtube.com/",
          "9:16 and 3 minutes or less, so YouTube files it as a Short." },
        { "youtube", "YouTube Video 16:9", "YouTube", 1920, 1080, 30, true, 10000, 15000, 384, 3600.0, 60, 600, 0,
          { 0.05f, 0.08f, 0.05f, 0.05f, 0.0f, 0.0f },
          "https://studio.youtube.com/",
          "1920 x 1080 for a full YouTube upload (visualiser, lyric video)." },
        { "square", "Square 1:1", "Other", 1080, 1080, 30, true, 8000, 12000, 320, 3600.0, 7, 60, 0,
          { 0.06f, 0.06f, 0.06f, 0.06f, 0.0f, 0.0f },
          "",
          "1080 x 1080 for anywhere else: X, Threads, Facebook, a website." },
    };
    return p;
}

inline int platformIndex (const char* id)
{
    const auto& p = platforms();
    for (int i = 0; i < (int) p.size(); ++i) if (std::string_view (p[(size_t) i].id) == id) return i;
    return 0;
}

// video bitrate for a clip, lowered if the file would go over the platform's size limit
inline int videoKbpsFor (const Platform& pl, int fps, double seconds)
{
    int kbps = fps >= 50 ? pl.videoKbps60 : pl.videoKbps30;
    if (pl.maxFileMB > 0 && seconds > 0)
    {
        const double budgetKbps = pl.maxFileMB * 8.0 * 1000.0 * 0.94 / seconds - pl.audioKbps;
        kbps = (int) std::max (2500.0, std::min ((double) kbps, budgetKbps));
    }
    return kbps;
}
} // namespace cntnt
