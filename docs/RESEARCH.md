# CNTNT research notes

## Platform export presets (Source/Platforms.h)

| Preset | Size | Length CNTNT allows | Why |
|---|---|---|---|
| TikTok | 1080 x 1920, 30/60 fps, H.264 + AAC | 10 min | 9:16 at 1080p is TikTok's recommended size. In-app upload caps: 287.6 MB iOS, 72 MB Android, 500 MB web. CNTNT keeps files under 280 MB and warns above 72 MB. |
| Instagram Reel | 1080 x 1920 | 3 min | Reels over 3 minutes aren't recommended to non-followers. |
| Instagram Story | 1080 x 1920 | 60 s | Stories take 60 s and split into 15 s slides. |
| Instagram Feed 4:5 | 1080 x 1350 | 15 min | Portrait feed post. |
| YouTube Short | 1080 x 1920 | 3 min | Square or vertical uploads up to 3 minutes are filed as Shorts (since 15 Oct 2024). |
| YouTube 16:9 | 1920 x 1080 | 60 min | Full upload (visualiser, lyric video). |
| Square | 1080 x 1080 | 60 min | X, Threads, Facebook, websites. |

Encoding: MP4, H.264 High profile, AAC-LC stereo at 48 kHz, moov atom at the front (fast start).
Video bitrates follow YouTube's upload table (1080p: 8 Mbps SDR at 24-30 fps, 12 Mbps at 48-60 fps; CNTNT uses
10-16 Mbps because the music visuals are high-detail and the platforms re-encode anyway).

Sources:
- YouTube recommended upload encoding settings: https://support.google.com/youtube/answer/1722171
- Three-minute YouTube Shorts: https://support.google.com/youtube/answer/15424877
- TikTok upload size limits by device (summarised from TikTok's help pages): https://kapwing.com/resources/the-best-tiktok-video-size-guide-for-2022/ , https://www.shopify.com/blog/tiktok-video-size
- Instagram Reels length and recommendation limit: https://buffer.com/resources/instagram-reels-length , https://influencermarketinghub.com/?p=83134

Safe zones (fractions of the frame kept clear for each app's caption, buttons and top bar) are set per preset
and drawn as yellow guides in the preview only; TYPE and TAGS always stay inside them.

## Feature parity with Visual Lab Pro (Greyland Audio), the reference the brief named

| Visual Lab Pro | CNTNT |
|---|---|
| 10+ modes, many styles each | 12 rooms x 8 styles (96) |
| Input gain and Intensity | Input (-20 to +20 dB), Intensity, plus a per-room mode knob |
| Full colour palette, beat-synced colour cycling | 441-colour palette (brand colours first), cycle every beat to 4 bars |
| Style cycling | Cycle styles on the beat grid |
| FX: Texture, Dither, Track, Glass with Mod, lock, reset | Same four with Mod, plus Chroma, Strobe, Invert, Lock FX, Random/Reset |
| Drag-in images per mode | Drop a picture/logo: used by the Picture room and the Body layer |
| Text mode: several lines, switching, styles, fonts | Lines with manual / beat switching, 6 animations x 6 styles, system fonts + TTF/OTF |
| Automation of nearly everything | Every look control is a DAW parameter |
| Performance mode with setlists and key map | Perform tab: setlist, look per song, number keys, auto look change |
| Multiple mode up to 36 tiles, linking | Multiple: 2 to 36 tiles, linked or per-tile room/style/colour |
| Standalone full-screen clean canvas | CNTNT app: full screen, hide controls |
| Factory + user presets | 30 looks + save your own |
| (not in Visual Lab) | Dancers, tags, camera with key-out, video clips, per-platform export, Send to phone |
