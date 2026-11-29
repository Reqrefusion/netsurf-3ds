# NetSurf 3DS video module

Self-contained video playback for the framebuffer frontend. The browser owns
only the overlay and input routing; decoding, audio and A/V sync live here.

## Layout

- `include/video_module.h` – public decoder/player API.
- `include/video_player.h` – full-screen overlay/input API.
- `src/video_module_dispatch.c` – runtime backend selection.
- `src/video_module.c` – MVD hardware H.264 backend (New 3DS).
- `src/video_module_sw.c` – FFmpeg software H.264/AAC backend.
- `src/video_player.c` – overlay, transport controls and URL download.
- `src/mp4_*`, `src/helixaac/` – MVD/Helix support code.
- `ffmpeg/` – prebuilt FFmpeg libraries and matching headers.

## Backends

Auto mode uses MVD when the console is a New 3DS and falls back to the
software decoder if MVD refuses the stream. Force one with
`sdmc:/3ds/video/backend`:

```
sw      # FFmpeg software (Azahar, Old 3DS)
mvd     # MVD hardware (New 3DS)
```

Delete the file for automatic selection.

The software path runs FFmpeg on a dedicated decoder thread with a six-frame
decode-ahead queue. Presentation uses a phase-locked clock (smooth real time,
gently pulled toward the NDSP position), 16 wave buffers and a first-frame
audio gate. Remote URLs are downloaded to `sdmc:/3ds/video/` with libcurl
before playback because the bundled FFmpeg has no TLS protocol.

## FFmpeg build

`ffmpeg/lib` and `ffmpeg/include` are an ARMv6 build with **assembly enabled**
(libavcodec 61 / FFmpeg 7.x). The previous libraries were built with
`--disable-asm`, which left H.264 IDCT and motion compensation in pure C and
made software decoding much slower on 3DS hardware. If these libraries are
rebuilt, keep the headers and libraries from the same build and keep ARM
assembly enabled.

## Page video detection

After an HTML page loads, the frontend scans its DOM for playable media:
`<video src>`, `<video><source>`, `<embed>`/`<object>`, and `og:video` /
`twitter:player:stream` meta tags. When one is found, a "Play video" bar is
drawn above the toolbar. Tap it, or press A with no link selected, to open the
first video in the player. The bar is contextual and disappears on pages
without a supported video.

## Controls

Top screen: video. Bottom screen: title, close, seek bar, play/pause,
-10/+10, volume and hints.

- A / tap Play: play or pause
- Left/Right or -10/+10: seek
- Up/Down: volume
- B / Escape / Menu: close the player

Only MP4/M4V/MOV with H.264 video is handled by the MVD backend. The MVD path
follows the New 3DS Internet Browser envelope: H.264 up to 854x480 at level
3.2; larger or higher-level streams are handed to the software backend. The
software backend also decodes AVI/MJPEG, MPEG-TS, and WebM/MKV with VP8/VP9
video and Opus/AAC audio, but high-resolution software video can be slower
than real time on Old 3DS and in Azahar; H.264 remains the recommended
format. HLS is not part of this build. The overlay is 2D; side-by-side 3D is
not composed.

Tap the progress bar to seek and the volume bar to set the level; the
transport buttons remain available for button-only use.
