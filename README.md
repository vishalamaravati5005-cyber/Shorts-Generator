# Shorts Generator

Offline C++ Win32 app: one prayer line = one 1080x1920, 5s, H.264 video.
Poppins Black/Bold, bg.mp3, icon and encoder embedded in the EXE.

Heading box 680x200, prayer box 680x720, wrap 680x1320, top/bottom 200px empty, 60px gap.

Build: pwsh -File tools/get_ffmpeg.ps1 ; cmake -S . -B build -A x64 ; cmake --build build --config Release
