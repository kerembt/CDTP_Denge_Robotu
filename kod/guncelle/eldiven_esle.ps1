# Eldiveni robotla eslestirir: eldivenin kendi 'hedef' ve 'kaydet' komutlarini USB'den gonderir.
# Robot karti degisirse asagidaki adresi degistir (robotun 'durum' ciktisindaki "robot MAC").
$ErrorActionPreference = "Continue"
$robot = "94:54:C5:D0:98:F8"

$kart = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '(CP210|CH340|CH910).*\((COM\d+)\)' })
if ($kart.Count -ne 1) {
  Write-Output ("ESLEME YAPILMADI: USB kart sayisi {0}. Yalniz eldivenin USB kablosu takili olmali." -f $kart.Count)
  exit 1
}
$null = $kart[0].Name -match '\((COM\d+)\)'
$sp = New-Object System.IO.Ports.SerialPort $Matches[1], 115200, 'None', 8, 'One'
$sp.DtrEnable = $false
function Sor($k, $sn) {
  if ($k) { Write-Output ("> " + $k); $sp.Write($k + "`n") }
  Start-Sleep -Milliseconds ([int]($sn * 1000))
  Write-Output $sp.ReadExisting()
}
function YenidenBaslat { $sp.RtsEnable = $true; Start-Sleep -Milliseconds 200; $sp.RtsEnable = $false }
try {
  $sp.RtsEnable = $false
  $sp.Open()
  YenidenBaslat
  $ilk = (Sor $null 6 | Out-String)
  Write-Output $ilk
  if ($ilk -notmatch 'CDTP eldiven') { Write-Output "ESLEME YAPILMADI: takili kart eldiven degil."; exit 1 }
  Sor "yardim" 1
  Sor "durum" 1
  Sor "disarm" 0.5
  Sor "hedef $robot" 1
  Sor "kaydet" 1.5
  Write-Output "---- Yeniden baslatildi, kayit denetleniyor ----"
  YenidenBaslat
  Sor $null 6
  Sor "durum" 1
  Write-Output "---- 10 s sonra ----"
  Start-Sleep -Seconds 10
  $null = $sp.ReadExisting()
  Sor "durum" 1
}
catch { Write-Output ("Seri hata: {0}" -f $_.Exception.Message) }
finally { if ($sp.IsOpen) { $sp.Close() } }
Write-Output "ISLEM BITTI"
