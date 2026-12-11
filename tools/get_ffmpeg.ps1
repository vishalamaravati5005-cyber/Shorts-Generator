$ErrorActionPreference='Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force -Path assets | Out-Null

if (-not (Test-Path assets/ffmpeg.exe)) {
  Write-Host "Downloading ffmpeg..."
  & curl.exe -L --retry 5 --retry-delay 3 --connect-timeout 30 -o ff.zip "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip"
  if($LASTEXITCODE -ne 0 -or -not (Test-Path ff.zip)){throw "ffmpeg download failed"}
  & 7z x ff.zip -offx -y | Out-Null
  if($LASTEXITCODE -ne 0){Expand-Archive ff.zip -DestinationPath ffx -Force}
  $e=Get-ChildItem ffx -Recurse -Filter ffmpeg.exe | Select-Object -First 1
  if(-not $e){throw "ffmpeg.exe not found in archive"}
  Copy-Item $e.FullName assets/ffmpeg.exe -Force
  $p=Get-ChildItem ffx -Recurse -Filter ffprobe.exe | Select-Object -First 1
  if($p){Copy-Item $p.FullName ffprobe.exe -Force}
  Remove-Item ff.zip -Force -ErrorAction SilentlyContinue
  Write-Host "ffmpeg ready: $((Get-Item assets/ffmpeg.exe).Length / 1MB) MB"
}

# Fonts are committed to the repo - verify they exist
foreach($f in @('Poppins-Black.ttf','Poppins-Bold.ttf')){
  if(-not (Test-Path "assets/$f")){throw "MISSING $f - should be in repo"}
  $size=(Get-Item "assets/$f").Length
  if($size -lt 100000){throw "Font $f too small ($size bytes)"}
  Write-Host "  asset OK: ${f}  $($size / 1KB) KB"
}

if(-not (Test-Path assets/bg.mp3)){
  Write-Host "Generating silent bg.mp3..."
  & assets/ffmpeg.exe -y -hide_banner -loglevel error -f lavfi -i "anullsrc=r=44100:cl=stereo" -t 5 -c:a libmp3lame -b:a 192k assets/bg.mp3
}

& assets/ffmpeg.exe -version | Select-Object -First 1
Write-Host "All assets ready"
