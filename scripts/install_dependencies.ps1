# Audio Link Sampler - installs yt-dlp.exe and ffmpeg.exe where the plugin looks for them.
# Run in PowerShell:  powershell -ExecutionPolicy Bypass -File install_dependencies.ps1
$ErrorActionPreference = "Stop"
$bin = Join-Path $env:APPDATA "AudioLinkSampler\bin"
New-Item -ItemType Directory -Force $bin | Out-Null

Write-Host "Downloading yt-dlp..."
Invoke-WebRequest "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe" -OutFile (Join-Path $bin "yt-dlp.exe")

Write-Host "Downloading ffmpeg..."
$zip = Join-Path $env:TEMP "ffmpeg_als.zip"
$tmp = Join-Path $env:TEMP "ffmpeg_als"
Invoke-WebRequest "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip" -OutFile $zip
Expand-Archive $zip $tmp -Force
$ff = Get-ChildItem $tmp -Recurse -Filter ffmpeg.exe | Select-Object -First 1
Copy-Item $ff.FullName (Join-Path $bin "ffmpeg.exe") -Force
Remove-Item $zip, $tmp -Recurse -Force

Write-Host "Done. Tools installed in $bin"
Write-Host "To update yt-dlp later:  & '$bin\yt-dlp.exe' -U"
