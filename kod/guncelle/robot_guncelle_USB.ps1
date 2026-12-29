# CDTP robotu USB ile yukleme: kartin kendi yukleme modunu ve Arduino IDE'nin esptool programini kullanir.
# Yalniz yazilim bolumu yazilir. Robotun kayitli ayarlari (kp, kd, ofset, yn_yon...) silinmez.
$ErrorActionPreference = "Continue"

$kart = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '(CP210|CH340|CH910).*\((COM\d+)\)' })
if ($kart.Count -ne 1) {
  Write-Output ("GUNCELLEME YAPILMADI: USB kart sayisi {0}. Yalniz robotun USB kablosu takili olmali." -f $kart.Count)
  $kart | ForEach-Object { Write-Output $_.Name }
  exit 1
}
$null = $kart[0].Name -match '\((COM\d+)\)'
$port = $Matches[1]

$bin = Get-ChildItem -Path (Join-Path (Split-Path -Parent $PSScriptRoot) "denge_robotu\build") -Recurse -Filter "denge_robotu.ino.bin" -ErrorAction SilentlyContinue |
       Sort-Object LastWriteTime -Descending | Select-Object -First 1
$sec = Join-Path $PSScriptRoot "boot_app0.bin"
$bol = Join-Path $PSScriptRoot "bolumler_min_spiffs.bin"   # iki yazilim bolumu: Bluetooth'tan yukleme icin gerekli
$arac = Get-ChildItem -Path (Join-Path $env:LOCALAPPDATA "Arduino15\packages\esp32\tools\esptool_py") -Recurse -Filter "esptool.exe" -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $bin)  { Write-Output "GUNCELLEME YAPILMADI: yazilim dosyasi (denge_robotu.ino.bin) bulunamadi."; exit 1 }
if (-not (Test-Path $sec) -or -not (Test-Path $bol)) { Write-Output "GUNCELLEME YAPILMADI: boot_app0.bin bulunamadi."; exit 1 }
if (-not $arac) { Write-Output "GUNCELLEME YAPILMADI: esptool.exe bulunamadi (Arduino IDE'de esp32 paketi kurulu olmali)."; exit 1 }

Write-Output ("Dosya : {0}" -f $bin.FullName)
Write-Output ("Tarih : {0}   Boyut: {1:N0} bayt   MD5: {2}" -f $bin.LastWriteTime, $bin.Length, (Get-FileHash -Algorithm MD5 $bin.FullName).Hash.ToLower())
Write-Output ("Port  : {0}" -f $port)
Write-Output ("Arac  : {0}" -f $arac.FullName)
Write-Output ""
Write-Output "Yaziliyor, yaklasik 2 dakika. 'Connecting....' yazisinda takilirsa ESP32 uzerindeki BOOT tusuna basili tut."

# Klasor adindaki Turkce harfler araca sorun cikarmasin diye dosyalar gecici klasore kopyalanir
$gecBin = Join-Path $env:TEMP "gr43_yazilim.bin"
$gecSec = Join-Path $env:TEMP "gr43_boot_app0.bin"
$gecBol = Join-Path $env:TEMP "gr43_bolumler.bin"
Copy-Item -LiteralPath $bin.FullName -Destination $gecBin -Force
Copy-Item -LiteralPath $sec -Destination $gecSec -Force
Copy-Item -LiteralPath $bol -Destination $gecBol -Force
$env:PYTHONIOENCODING = "utf-8:replace"

# Eldivenin karti takiliysa robot yazilimi ona yazilmasin
$bilgi = (& $arac.FullName --port $port --baud 115200 read_mac 2>&1 | Out-String)
if ($bilgi -match '30:76:f5:92:31:ac') {
  Write-Output "GUNCELLEME YAPILMADI: takili kart eldiven. Eldiveni cikar, robotun kablosunu tak."
  exit 1
}

$surum = (& $arac.FullName version 2>&1 | Out-String)
$komut = "write_flash"
if ($surum -match 'v([5-9]|\d\d)\.') { $komut = "write-flash" }
& $arac.FullName --chip esp32 --port $port --baud 115200 $komut 0x8000 $gecBol 0xe000 $gecSec 0x10000 $gecBin 2>&1 |
  ForEach-Object { "$_" } | Where-Object { $_ -notmatch '^\s*Writing at .*(\d\d?|\d\.\d) ?%' -or $_ -match '\b[05]0(\.0)? ?%' }
if ($LASTEXITCODE -ne 0) {
  Write-Output ("GUNCELLEME YAPILMADI: esptool hata kodu {0}. Arduino IDE seri ekrani aciksa kapat, tekrar dene." -f $LASTEXITCODE)
  exit 1
}
Write-Output ""
Write-Output "BASARILI, yazilim yuklendi. Robot 15 saniye yatik ve hareketsiz kalsin, durumu okunuyor..."

try {
  $sp = New-Object System.IO.Ports.SerialPort $port, 115200, 'None', 8, 'One'
  $sp.DtrEnable = $false
  $sp.RtsEnable = $false
  $sp.Open()
  Start-Sleep -Seconds 15
  $sp.Write("durum`n")
  Start-Sleep -Seconds 2
  # ayar_gonder.txt icindeki satirlar (set ..., kaydet) bir kez robota gonderilir
  $ayar = Join-Path $PSScriptRoot "ayar_gonder.txt"
  if (Test-Path -LiteralPath $ayar) {
    foreach ($satir in @(Get-Content -LiteralPath $ayar | Where-Object { $_.Trim() })) {
      Write-Output ("> " + $satir.Trim())
      $sp.Write($satir.Trim() + "`n")
      Start-Sleep -Milliseconds 700
    }
    Clear-Content -LiteralPath $ayar
  }
  $sp.Write("liste`n")
  Start-Sleep -Seconds 3
  Write-Output $sp.ReadExisting()
}
catch { Write-Output ("Durum okunamadi: {0}" -f $_.Exception.Message) }
finally { if ($sp -and $sp.IsOpen) { $sp.Close() } }
Write-Output "ISLEM BITTI"
