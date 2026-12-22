# LisaIPTV in a window on this computer (Docker Desktop with WSL 2 on Windows 11). No TV needed.
#   Keys: arrows move, Enter is OK, Esc is Back, F1 Settings, F2 Search, Space pauses. Ctrl+V pastes into a text field.
#   A size of your own: .\try.ps1 -Size 1280x720
# The video opens in a second window (on the TV it plays inside the app). The account you sign in with stays in the Docker
# volume "origin-iptv-home" on this computer; `docker volume rm origin-iptv-home` forgets it.
param([string]$Size = "")
$root = (Resolve-Path $PSScriptRoot).Path -replace '\\', '/'
docker volume create origin-iptv-home | Out-Null
# the graphics card, where Docker can reach it; without it the processor draws, in a smaller window
$gpu = @(); $env:MSYS_NO_PATHCONV = "1"
docker run --rm --device /dev/dxg -v /usr/lib/wsl:/usr/lib/wsl:ro origin-iptv-build test -e /usr/lib/wsl/lib/libd3d12.so
if ($LASTEXITCODE -eq 0) { $gpu = @("--device", "/dev/dxg", "-v", "/usr/lib/wsl:/usr/lib/wsl:ro", "-e", "LD_LIBRARY_PATH=/usr/lib/wsl/lib", "-e", "GALLIUM_DRIVER=d3d12") }
if (-not $Size) {
  $Size = "1280x720"
  $w = (Get-CimInstance Win32_VideoController | Where-Object CurrentHorizontalResolution | Select-Object -First 1).CurrentHorizontalResolution
  if ($gpu.Count -and $w) { $w = [int]([math]::Floor($w * 0.91 / 32) * 32); $Size = "${w}x$([int]($w * 9 / 16))" } # most of the screen
}
docker run --rm --name origin-iptv @gpu `
  -v "${root}:/src" -v origin-iptv-objs:/src/build -v origin-iptv-home:/root `
  -v /run/desktop/mnt/host/wslg:/mnt/wslg -v /run/desktop/mnt/host/wslg/.X11-unix:/tmp/.X11-unix `
  -e DISPLAY=:0 -e PULSE_SERVER=unix:/mnt/wslg/PulseServer -e SDL_AUDIODRIVER=pulseaudio `
  -e SB_SHOW=1 -e "SB_WINDOW=$Size" -e LANG=en_US.UTF-8 -w /src origin-iptv-build `
  bash -c '[ -x build/linux/stremioorigin ] || tools/build.sh linux; exec build/linux/stremioorigin 2>/root/last.log'
