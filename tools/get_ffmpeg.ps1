$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force -Path assets | Out-Null
if (-not (Test-Path assets/ffmpeg.exe)) {
  Write-Host "Downloading ffmpeg..."
  curl.exe -L --retry 3 -o ff.zip "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip"
  if ($LASTEXITCODE -ne 0) { throw "ffmpeg download failed" }
  7z x ff.zip -offmpeg_tmp -y | Out-Null
  $exe = Get-ChildItem ffmpeg_tmp -Recurse -Filter ffmpeg.exe | Select-Object -First 1
  Copy-Item $exe.FullName assets/ffmpeg.exe -Force
  Remove-Item ff.zip, ffmpeg_tmp -Recurse -Force
}
if (-not (Test-Path assets/bg.mp3)) {
  Write-Host "Generating silent bg.mp3..."
  & assets/ffmpeg.exe -y -hide_banner -loglevel error -f lavfi -i "anullsrc=r=44100:cl=stereo" -t 5 -c:a libmp3lame -b:a 192k assets/bg.mp3
}
Write-Host "All assets ready"
