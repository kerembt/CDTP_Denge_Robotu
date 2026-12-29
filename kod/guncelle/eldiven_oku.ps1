# Eldivenin ESP32 kartini okur: MAC adresi, acilis yazilari ve icindeki yazilimin yedegi.
# Karta hicbir sey yazmaz. Bilgisayarda yalniz eldivenin USB kablosu takili olmali.
$ErrorActionPreference = "Continue"
$robotMac = "94:54:c5:d0:98:f8"

$kart = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '(CP210|CH340|CH910|USB Seri|USB Serial|USB-SERIAL).*\((COM\d+)\)' })
if ($kart.Count -ne 1) {
  Write-Output ("OKUMA YAPILMADI: USB kart sayisi {0}. Yalniz eldivenin USB kablosu takili olmali." -f $kart.Count)
  $kart | ForEach-Object { Write-Output $_.Name }
  exit 1
}
$null = $kart[0].Name -match '\((COM\d+)\)'
$port = $Matches[1]
Write-Output ("Port : {0}  {1}" -f $port, $kart[0].Name)

$arac = Get-ChildItem -Path (Join-Path $env:LOCALAPPDATA "Arduino15\packages\esp32\tools\esptool_py") -Recurse -Filter "esptool.exe" -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $arac) { Write-Output "OKUMA YAPILMADI: esptool.exe bulunamadi."; exit 1 }
$env:PYTHONIOENCODING = "utf-8:replace"

$bilgi = (& $arac.FullName --port $port --baud 115200 flash_id 2>&1 | Out-String)
Write-Output $bilgi
if ($bilgi -match $robotMac) { Write-Output "OKUMA YAPILMADI: takili kart robotun karti, eldiveninki degil."; exit 1 }
if ($bilgi -notmatch 'MAC:') { Write-Output "OKUMA YAPILMADI: karta baglanilamadi. Seri ekran aciksa kapat, tekrar dene."; exit 1 }

Write-Output "---- Acilis yazilari (12 s) ----"
try {
  $sp = New-Object System.IO.Ports.SerialPort $port, 115200, 'None', 8, 'One'
  $sp.DtrEnable = $false
  $sp.RtsEnable = $true
  $sp.Open()
  Start-Sleep -Milliseconds 200
  $sp.RtsEnable = $false
  Start-Sleep -Seconds 12
  Write-Output $sp.ReadExisting()
}
catch { Write-Output ("Seri okunamadi: {0}" -f $_.Exception.Message) }
finally { if ($sp -and $sp.IsOpen) { $sp.Close() } }

Write-Output "---- Yazilim yedegi ----"
$gec = Join-Path $env:TEMP "gr43_eldiven.bin"
Remove-Item -LiteralPath $gec -ErrorAction SilentlyContinue
& $arac.FullName --port $port --baud 460800 read_flash 0x0 0x200000 $gec 2>&1 | ForEach-Object { "$_" } | Select-Object -Last 4
if (Test-Path $gec) {
  Copy-Item -LiteralPath $gec -Destination (Join-Path $PSScriptRoot "eldiven_yedek.bin") -Force
  Write-Output ("Yedek: {0:N0} bayt" -f (Get-Item $gec).Length)
} else { Write-Output "Yedek alinamadi." }
Write-Output "ISLEM BITTI"
