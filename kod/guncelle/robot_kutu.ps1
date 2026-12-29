# Robotun kara kutusunu USB'den okuyup son_kutu.log dosyasina yazar. Robot durmus olmali (dengede degil).
# Robot takilana kadar 5 dakika bekler. Eldiven takiliysa onu atlar.
$log = Join-Path $PSScriptRoot "son_kutu.log"
Set-Content -LiteralPath $log -Value ("Okuma basladi {0}" -f (Get-Date)) -Encoding UTF8
function Yaz($m) { Write-Host $m; Add-Content -LiteralPath $log -Value $m -Encoding UTF8 }
$son = (Get-Date).AddMinutes(5)
$tamam = $false
Write-Host "Robot araniyor, USB kablosunu tak..."
while (-not $tamam -and (Get-Date) -lt $son) {
  $kart = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '(CP210|CH340|CH910).*\((COM\d+)\)' })
  foreach ($k in $kart) {
    $null = $k.Name -match '\((COM\d+)\)'
    $port = $Matches[1]
    $sp = New-Object System.IO.Ports.SerialPort $port, 115200, 'None', 8, 'One'
    $sp.ReadBufferSize = 262144
    $sp.DtrEnable = $false
    $sp.RtsEnable = $false
    try {
      $sp.Open()
      $cevap = ""
      for ($i = 0; $i -lt 12 -and $cevap -notmatch 'motor EN' -and $cevap -notmatch 'CDTP eldiven|STA MAC 30:76'; $i++) {
        $sp.Write("durum`n")
        Start-Sleep -Seconds 1
        $cevap += $sp.ReadExisting()
      }
      if ($cevap -match 'motor EN') {
        Yaz $cevap
        foreach ($n in 0..3) {
          $null = $sp.ReadExisting()
          $sp.Write("kutu $n`n")
          $c = ""
          $bit = (Get-Date).AddSeconds(12)
          while ((Get-Date) -lt $bit -and $c -notmatch 'KUTU BITTI|KUTU BOS|dur.*yaz|Bilinmeyen') { Start-Sleep -Milliseconds 200; $c += $sp.ReadExisting() }
          Add-Content -LiteralPath $log -Value $c -Encoding UTF8
          Write-Host ("kayit {0}: {1} karakter" -f $n, $c.Length)
          if ($c -match 'KUTU BOS|dur.*yaz|Bilinmeyen') { break }
        }
        $tamam = $true
        break
      }
    }
    catch { Yaz ("{0}: {1}" -f $port, $_.Exception.Message) }
    finally { if ($sp.IsOpen) { $sp.Close() } }
  }
  if (-not $tamam) { Start-Sleep -Seconds 1 }
}
if ($tamam) { Yaz "ISLEM BITTI" } else { Yaz "OKUMA YAPILMADI: robot bulunamadi." }
