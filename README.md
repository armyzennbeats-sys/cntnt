# CNTNT

**See it. Send it.** The plugin that turns your track into content, by World Is Bond.

CNTNT listens to your music and draws visuals that move with it: a royal-blue tiled room with chrome dancers,
scopes, meters, liquid chrome, space, code rain and more. Add your title, artist name and release date, tag the
kick, snare and vocal, film yourself, then export a video sized for TikTok, Instagram or YouTube and send it
straight to your phone.

VST3 (Windows + Mac), AU (Mac), and the CNTNT app (standalone) for full-screen visuals and filming.

## Install

- **Windows:** download `CNTNT-Windows-Setup.exe` from [Releases](../../releases/latest) and run it
  (SmartScreen: More info > Run anyway). Or in PowerShell: `irm https://raw.githubusercontent.com/armyzennbeats-sys/cntnt/main/install.ps1 | iex`
- **Mac:** in Terminal: `curl -fsSL https://raw.githubusercontent.com/armyzennbeats-sys/cntnt/main/install.sh | bash`

## Make a video in Cubase

1. Insert CNTNT on the **Stereo Out** (or any track). It doesn't change the sound.
2. Get the song in: drag your bounced mix onto CNTNT, **or** press **REC** in CNTNT, play the part in Cubase, stop.
3. Drag the white box in the clip bar over the part you want (it snaps to beats; Shift to move freely).
4. Pick a look (the arrows next to the look name), then change the Room, Body, Type and Tags tabs.
5. Choose **TikTok / Instagram Reel / YouTube Short...** and press **Export video**.
6. **Send it**: scan the QR code with your phone (same Wi-Fi) and tap *Save video*, or *Open upload page*.

Exports land in `Documents\CNTNT\Exports\<platform>` with a cover picture next to each video.

## Tabs

| Tab | What it does |
|---|---|
| Room | 12 rooms x 8 styles, mode knob, input and intensity, 3 colours, cycle styles/colours on the beat |
| Body | Dancers (1 or 2, six dances), a picture or logo, a video clip, or your camera (key out a plain background) |
| Type | Your lines, changed by hand or every beat/bar; 6 animations, 6 styles, any font |
| Tags | Vox / Bass / Kick / Hats / Snare boxes that follow the dancers or you, with level or tempo |
| FX | Texture, Dither, Glass, Track with Mod; Chroma, Strobe, Invert; lock, random, reset |
| Multiple | 2 to 36 tiles, linked or each with its own room, style and colours |
| Perform | Setlist with a look per song, number keys, auto look change, full screen |

Keys: 1-9 setlist, Space play/stop, Left/Right look, Up/Down style, C colour cycle, S strobe (hold), I invert flash,
H hide controls, F full screen (app), Esc back.

## Camera

The CNTNT app films you with any webcam or camera Windows/macOS can see (**Body > Camera > Open**, then
**Film a take with the clip**). The take is saved in `Documents/CNTNT/Takes` and is used in the export.
On Windows the plug-in can use the camera inside Cubase too. On a Mac, a plug-in can only use the camera if the
DAW asks macOS for camera access, so film in the app.

## Notes

- Send to phone works on your home or studio Wi-Fi (both devices on the same network). Nothing is uploaded
  anywhere; the link stops when CNTNT closes. On guest or hotel Wi-Fi that blocks devices from seeing each other,
  use *Show the file* and AirDrop / Nearby Share instead.
- Posting needs the app or website of each platform: CNTNT opens the right page and shows you the file.
- Platform sizes and limits: see [docs/RESEARCH.md](docs/RESEARCH.md).

Fonts: Heros (TeX Gyre Heros, GUST Font License). QR codes: Nayuki QR Code generator (MIT).
