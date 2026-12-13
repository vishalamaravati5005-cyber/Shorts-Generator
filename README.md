# Shorts Generator v4 — Universal

**One native C++ EXE for every Windows: 7 / 8 / 10 / 11, 32-bit AND 64-bit.**
Built as a single Win32 (x86) static-CRT app — runs natively on 32-bit Windows
and under WOW64 on 64-bit Windows. No VC++ redistributables, no internet needed,
Poppins fonts + pre-encoded bg.mp3 (AAC) embedded inside the EXE.

## Speed (bulk, CPU)
- Parallel H.264 encoder pool: up to one encoder per CPU core (2–16, auto)
- Audio is pre-encoded once (AAC) and muxed directly — zero runtime audio work
- Status bar shows live `Generated X / Y videos (%)` + encoder count

## Video spec
1080x1920, 5s, 30fps, H.264 + AAC, black background.
Heading "TODAY PRAYER" (Poppins-Black, yellow) in fixed 680x200 @ y300.
Prayer (Poppins-Bold, white, top-aligned) in fixed 680x720 right below heading,
every line centered on the video center axis; top/bottom 200px always empty;
heading and prayer boxes are clipped and can never touch.

## Run
- Portable: `Portable/ShortsGenerator.exe`
- Installer: `Installer/ShortsGenerator-Setup.exe`

Fonts: Poppins (OFL, Google Fonts). Music: bundled bg.mp3-derived AAC.
