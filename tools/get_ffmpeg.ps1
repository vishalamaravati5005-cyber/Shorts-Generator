$ErrorActionPreference='Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force -Path assets | Out-Null
if (-not (Test-Path assets/ffmpeg.exe)) {
  $urls=@('https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip',
          'https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip')
  $ok=$false
  foreach($u in $urls){
    for($i=1;$i -le 3 -and -not $ok;$i++){
      Write-Host "download ffmpeg attempt $i"
      & curl.exe -L --retry 3 --retry-delay 5 --connect-timeout 30 -o ff.zip $u
      if($LASTEXITCODE -eq 0 -and (Test-Path ff.zip) -and (Get-Item ff.zip).Length -gt 10000000){$ok=$true}
      else{Start-Sleep 5}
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
}
if(-not (Test-Path assets/bg.mp3)){
  & assets/ffmpeg.exe -y -hide_banner -loglevel error -f lavfi -i "anullsrc=r=44100:cl=stereo" -t 5 -c:a libmp3lame -b:a 192k assets/bg.mp3
}
foreach($f in @('Poppins-Black.ttf','Poppins-Bold.ttf')){
  if(-not (Test-Path "assets/$f")){& curl.exe -L -o "assets/$f" "https://raw.githubusercontent.com/google/fonts/main/ofl/poppins/$f"}
}
& assets/ffmpeg.exe -version | Select-Object -First 1
