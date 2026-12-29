# Robotun Bluetooth ciktisini surekli son_kayit.log dosyasina yazar. Kopunca kendisi yeniden baglanir.
# Arduino IDE seri ekrani kapali olmali. komut.txt dosyasina yazilan satirlari robota gonderir.
$log = Join-Path $PSScriptRoot "son_kayit.log"
$kom = Join-Path $PSScriptRoot "komut.txt"
Set-Content -Path $log -Value ("Kayit basladi {0}" -f (Get-Date)) -Encoding UTF8
if (Test-Path $kom) { Clear-Content $kom }
function Yaz($m) { Write-Host $m; Add-Content -Path $log -Value $m -Encoding UTF8 }
while ($true) {
  $sp = $null
  try {
    $k = Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match '^BTHENUM.*00001101.*9454C5D0' } | Select-Object -First 1
    if (-not ($k.Name -match '(COM\d+)')) { throw "Robotun Bluetooth portu yok, denge_43 ile esles" }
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
        foreach ($s in $satirlar) { if ($s.Trim()) { $sp.Write($s.Trim() + "`n"); Yaz ("> " + $s.Trim()); Start-Sleep -Milliseconds 300 } }
      }
      if (((Get-Date) - $sonVeri).TotalSeconds -gt 20) { $sp.Write("durum`n"); $sonVeri = Get-Date }
    }
  }
  catch { Yaz ("[{0:HH:mm:ss}] KOPTU: {1}" -f (Get-Date), $_.Exception.Message) }
  finally { if ($sp) { try { $sp.Close() } catch {} } }
  Start-Sleep -Seconds 3
}
