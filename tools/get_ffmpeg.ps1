$ErrorActionPreference = "Stop"
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force -Path assets | Out-Null

if (-not (Test-Path "assets\ffmpeg.exe")) {
  Write-Host "Downloading ffmpeg..."
  curl.exe -L --retry 3 -o ff.zip "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip"
  if($LASTEXITCODE -ne 0){throw "ffmpeg download failed"}
  & 7z x ff.zip -offx -y | Out-Null
  $e=Get-ChildItem ffx -Recurse -Filter ffmpeg.exe | Select-Object -First 1
  Copy-Item $e.FullName "assets\ffmpeg.exe" -Force
  $p=Get-ChildItem ffx -Recurse -Filter ffprobe.exe | Select-Object -First 1
  if($p){Copy-Item $p.FullName ffprobe.exe -Force}
  Remove-Item ff.zip -Force; Remove-Item ffx -Recurse -Force
  Write-Host "ffmpeg ready"
}

if (-not (Test-Path "assets\bg.mp3")) {
  & "assets\ffmpeg.exe" -y -hide_banner -loglevel error -f lavfi -i "anullsrc=r=44100:cl=stereo" -t 5 -c:a libmp3lame -b:a 192k "assets\bg.mp3"
  Write-Host "bg.mp3 generated"
}

# Fonts from jsDelivr CDN - always reliable
$fonts = @{
  "Poppins-Black.ttf" = "https://cdn.jsdelivr.net/gh/google/fonts@main/ofl/poppins/Poppins-Black.ttf"
  "Poppins-Bold.ttf"  = "https://cdn.jsdelivr.net/gh/google/fonts@main/ofl/poppins/Poppins-Bold.ttf"
}
foreach($name in $fonts.Keys){
  $path="assets\$name"
  if(-not (Test-Path $path) -or (Get-Item $path).Length -lt 50000){
    Write-Host "Downloading $name from jsDelivr..."
    curl.exe -L --retry 3 -o $path $fonts[$name]
    $sz=(Get-Item $path).Length
    if($sz -lt 50000){throw "font $name too small: $sz"}
    Write-Host "  OK: $sz bytes"
  } else {
    Write-Host "$name exists"
  }
}
Write-Host "ALL ASSETS READY"
