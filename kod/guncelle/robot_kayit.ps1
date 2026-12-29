# Robotun Bluetooth ciktisini surekli son_kayit.log dosyasina yazar. Kopunca kendisi yeniden baglanir.
# Arduino IDE seri ekrani kapali olmali. komut.txt dosyasina yazilan satirlari robota gonderir.
$log = Join-Path $PSScriptRoot "son_kayit.log"
$kom = Join-Path $PSScriptRoot "komut.txt"
Set-Content -Path $log -Value ("Kayit basladi {0}" -f (Get-Date)) -Encoding UTF8
if (Test-Path $kom) { Clear-Content $kom }
function Yaz($m) { Write-Host $m; Add-Content -Path $log -Value $m -Encoding UTF8 }
# komut.txt icine "!yukle" yazilinca build klasorundeki yazilimi Bluetooth'tan yukler (robot yatik ve durmus olmali)
function Yukle($p) {
  $f = Get-ChildItem -Path (Join-Path (Split-Path -Parent $PSScriptRoot) "denge_robotu\build") -Recurse -Filter "denge_robotu.ino.bin" | Sort-Object LastWriteTime -Descending | Select-Object -First 1
  $veri = [IO.File]::ReadAllBytes($f.FullName)
  $md5 = (Get-FileHash -Algorithm MD5 $f.FullName).Hash.ToLower()
  Yaz ("YUKLEME basliyor: {0} bayt, {1}" -f $veri.Length, $md5)
  $p.ReadTimeout = 15000
  $p.NewLine = "`n"
  $null = $p.ReadExisting()
  $p.Write("guncelle $($veri.Length) $md5`n")
  function Bekle($on) { while ($true) { $s = $p.ReadLine().Trim(); if ($s -like "OTA HATA*") { throw $s }; if ($s -like "$on*") { return $s } } }
  $null = Bekle "OTA HAZIR"
  $g = 0; $yz = 0; $bas = Get-Date
  while ($g -lt $veri.Length) {
    $n = [Math]::Min(480, $veri.Length - $g)
    $p.Write($veri, $g, $n)
    $g += $n
    $ok = Bekle "OTA OK"
    if ($ok -ne "OTA OK $g") { throw "sira hatasi: $ok" }
    $y = [int](100 * $g / $veri.Length)
    if ($y -ge $yz + 10) { $yz = $y; Yaz ("YUKLEME %{0}" -f $y) }
  }
  $null = Bekle "OTA BITTI"
  Yaz ("YUKLEME BASARILI, {0:N0} saniye. Robot yeniden basliyor." -f ((Get-Date) - $bas).TotalSeconds)
}
while ($true) {
  $sp = $null
  try {
    $hepsi = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match '^BTHENUM.*00001101' })
    $k = $hepsi | Where-Object { $_.DeviceID -match '9454C5D0' -and $_.Name -match 'COM\d+' } | Select-Object -First 1
    if (-not ($k.Name -match '(COM\d+)')) { throw ("Robotun Bluetooth portu yok, denge_43 kaydini silip yeniden esles. Portlar: " + ([System.IO.Ports.SerialPort]::GetPortNames() -join ',')) }
    $port = $Matches[1]
    $sp = New-Object System.IO.Ports.SerialPort $port, 115200, 'None', 8, 'One'
    $sp.WriteTimeout = 5000
    $sp.Open()
    Yaz ("[{0:HH:mm:ss}] BAGLANDI {1}" -f (Get-Date), $port)
    $sp.Write("durum`n")
    $sonVeri = Get-Date
    while ($true) {
      Start-Sleep -Milliseconds 150
      $m = $sp.ReadExisting()
      if ($m) { $sonVeri = Get-Date; Yaz ("[{0:HH:mm:ss}] {1}" -f (Get-Date), $m.TrimEnd()) }
      if ((Test-Path $kom) -and (Get-Item $kom).Length -gt 0) {
        $satirlar = Get-Content $kom
        Clear-Content $kom
        foreach ($s in $satirlar) { if ($s.Trim() -eq "!yukle") { Yukle $sp; throw "yukleme bitti, yeniden baglaniliyor" } elseif ($s.Trim()) { $sp.Write($s.Trim() + "`n"); Yaz ("> " + $s.Trim()); Start-Sleep -Milliseconds 300 } }
      }
      if (((Get-Date) - $sonVeri).TotalSeconds -gt 20) { $sp.Write("durum`n"); $sonVeri = Get-Date }
    }
  }
  catch { Yaz ("[{0:HH:mm:ss}] KOPTU: {1}" -f (Get-Date), $_.Exception.Message) }
  finally { if ($sp) { try { $sp.Close() } catch {} } }
  Start-Sleep -Seconds 3
}
