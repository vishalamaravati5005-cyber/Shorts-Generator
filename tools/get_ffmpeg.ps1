$ErrorActionPreference='Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force -Path assets | Out-Null

# Download ffmpeg if missing
if (-not (Test-Path assets/ffmpeg.exe)) {
  Write-Host "Downloading ffmpeg..."
  $urls=@('https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip',
          'https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip')
  $ok=$false
  foreach($u in $urls){
    for($i=1;$i -le 3 -and -not $ok;$i++){
      Write-Host "attempt $i: $u"
      & curl.exe -L --retry 5 --retry-delay 3 --connect-timeout 30 -o ff.zip $u
      if($LASTEXITCODE -eq 0 -and (Test-Path ff.zip) -and (Get-Item ff.zip).Length -gt 10000000){$ok=$true;break}
      Start-Sleep 5
    }
    if($ok){break}
  }
  if(-not $ok){throw "ffmpeg download failed"}
  if(Test-Path ffx){Remove-Item ffx -Recurse -Force}
  & 7z x ff.zip -offx -y | Out-Null
  if($LASTEXITCODE -ne 0){Expand-Archive ff.zip -DestinationPath ffx -Force}
  $e=Get-ChildItem ffx -Recurse -Filter ffmpeg.exe | Select-Object -First 1
  Copy-Item $e.FullName assets/ffmpeg.exe -Force
  $p=Get-ChildItem ffx -Recurse -Filter ffprobe.exe | Select-Object -First 1
  if($p){Copy-Item $p.FullName ffprobe.exe -Force}
  Remove-Item ff.zip -Force -ErrorAction SilentlyContinue
  Write-Host "ffmpeg extracted: $((Get-Item assets/ffmpeg.exe).Length / 1MB) MB"
}

# Generate silent bg.mp3 if missing
if(-not (Test-Path assets/bg.mp3)){
  Write-Host "Generating silent bg.mp3..."
  & assets/ffmpeg.exe -y -hide_banner -loglevel error -f lavfi -i "anullsrc=r=44100:cl=stereo" -t 5 -c:a libmp3lame -b:a 192k assets/bg.mp3
}

# Download fonts from multiple sources (reliable)
$fonts=@('Poppins-Black.ttf','Poppins-Bold.ttf')
$sources=@(
  'https://raw.githubusercontent.com/google/fonts/main/ofl/poppins/',
  'https://github.com/google/fonts/raw/main/ofl/poppins/',
  'https://fonts.google.com/download?family=Poppins'
)
foreach($f in $fonts){
  if(-not (Test-Path "assets/$f") -or (Get-Item "assets/$f").Length -lt 100000){
    Write-Host "Downloading $f..."
    $ok=$false
    foreach($src in $sources){
      $url="$src$f"
      Write-Host "  trying: $url"
      & curl.exe -L --retry 3 --retry-delay 2 --connect-timeout 30 -o "assets/$f" $url
      if($LASTEXITCODE -eq 0 -and (Test-Path "assets/$f") -and (Get-Item "assets/$f").Length -gt 100000){
        $ok=$true;break
      }
    }
    if(-not $ok){throw "Failed to download $f from all sources"}
    Write-Host "  $f downloaded: $((Get-Item "assets/$f").Length / 1KB) KB"
  }
}

# Verify fonts are valid
Write-Host "Verifying fonts..."
foreach($f in $fonts){
  $path="assets/$f"
  $size=(Get-Item $path).Length
  if($size -lt 100000){throw "Font $f too small ($size bytes) - likely corrupt"}
  $header=[System.IO.File]::ReadAllBytes($path)[0..3]
  if([System.Text.Encoding]::ASCII.GetString($header) -ne "OTTO" -and [System.Text.Encoding]::ASCII.GetString($header) -ne "true"){
    throw "Font $f has invalid header - not a valid TTF/OTF"
  }
  Write-Host "  $f OK ($size bytes)"
}

& assets/ffmpeg.exe -version | Select-Object -First 1
Write-Host "All assets ready"
