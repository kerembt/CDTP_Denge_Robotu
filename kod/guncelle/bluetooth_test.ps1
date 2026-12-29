# CDTP robotu Bluetooth baglanti testi. Robota yalniz okuma komutu (durum) gonderir, motor calistirmaz.
# Robotun Bluetooth seri portunu kendisi bulur. Once Windows'ta denge_43 ile eslesmis olmali.
param([int]$Dakika = 4, [string[]]$Komut = @())

$aday = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match '^BTHENUM\\\{00001101.*9454C5D0' -and $_.Name -match '\((COM\d+)\)' })
if ($aday.Count -eq 0) { Write-Output "TEST YAPILMADI: robotun Bluetooth portu yok. Once denge_43 ile esles."; exit 1 }
$null = $aday[0].Name -match '\((COM\d+)\)'
$port = $Matches[1]
Write-Output ("Bluetooth portu: {0}" -f $port)

function PortAc {
  $p = New-Object System.IO.Ports.SerialPort $port, 115200, 'None', 8, 'One'
  $p.ReadTimeout = 5000
  $p.WriteTimeout = 5000
  $t = Get-Date
  $p.Open()
  Write-Host ("{0:HH:mm:ss} baglandi ({1:N1} s surdu)" -f (Get-Date), ((Get-Date) - $t).TotalSeconds)
  Start-Sleep -Milliseconds 700
  $null = $p.ReadExisting()
  return $p
}
function Sor($p, $k) {
  $null = $p.ReadExisting()
  $p.Write("$k`n")
  $m = ""
  $son = (Get-Date).AddSeconds(5)
  while ((Get-Date) -lt $son) {
    Start-Sleep -Milliseconds 100
    $yeni = $p.ReadExisting()
    if ($m -and -not $yeni) { break }
    $m += $yeni
  }
  return $m
}

$sp = $null; $soru = 0; $cevap = 0; $hata = 0; $acilis = 0; $sonMetin = ""
$bitis = (Get-Date).AddMinutes($Dakika)
while ((Get-Date) -lt $bitis) {
  try {
    if (-not $sp) {
      $sp = PortAc; $acilis++
      if ($acilis -eq 1) { foreach ($k in $Komut) { Write-Output ("> " + $k); Write-Output (Sor $sp $k) } }
    }
    $soru++
    $m = Sor $sp "durum"
    if ($m -match 'durum:') { $cevap++; $sonMetin = $m } else { Write-Output ("{0:HH:mm:ss} cevap gelmedi" -f (Get-Date)) }
    Start-Sleep -Seconds 4
  }
  catch {
    $hata++
    Write-Output ("{0:HH:mm:ss} HATA: {1}" -f (Get-Date), $_.Exception.Message)
    if ($sp) { try { $sp.Close() } catch {}; $sp = $null }
    Start-Sleep -Seconds 3
  }
}
if ($sp) { try { $sp.Close() } catch {} }
Write-Output ""
Write-Output ("Sonuc: {0} soru, {1} cevap, {2} hata, {3} kez baglandi" -f $soru, $cevap, $hata, $acilis)
Write-Output $sonMetin
Write-Output "TEST BITTI"
