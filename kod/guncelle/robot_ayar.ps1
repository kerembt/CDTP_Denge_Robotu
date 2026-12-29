# ayar_gonder.txt icindeki satirlari (set ..., kaydet) USB'den robota gonderir. Yazilim yuklemez.
# Robot takilana kadar 3 dakika bekler. Eldiven de takiliysa onu atlar.
$dosya = Join-Path $PSScriptRoot "ayar_gonder.txt"
$satirlar = @(Get-Content -LiteralPath $dosya -ErrorAction SilentlyContinue | Where-Object { $_.Trim() })
if ($satirlar.Count -eq 0) { Write-Output "AYAR YAPILMADI: gonderilecek satir yok."; exit 1 }
$son = (Get-Date).AddMinutes(3)
$tamam = $false
Write-Output "Robot araniyor..."
while (-not $tamam -and (Get-Date) -lt $son) {
  $kart = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '(CP210|CH340|CH910).*\((COM\d+)\)' })
  foreach ($k in $kart) {
    $null = $k.Name -match '\((COM\d+)\)'
    $port = $Matches[1]
    $sp = New-Object System.IO.Ports.SerialPort $port, 115200, 'None', 8, 'One'
    $sp.DtrEnable = $false
    $sp.RtsEnable = $false
    try {
      $sp.Open()
      $cevap = ""
      for ($i = 0; $i -lt 8 -and $cevap -notmatch 'durum: \w+' -and $cevap -notmatch 'CDTP eldiven|STA MAC 30:76'; $i++) {
        $sp.Write("durum`n")
        Start-Sleep -Seconds 1
        $cevap += $sp.ReadExisting()
      }
      if ($cevap -match 'durum: \w+' -and $cevap -match 'motor EN') {
        Write-Output ("Robot: {0}" -f $port)
        foreach ($s in $satirlar) {
          Write-Output ("> " + $s.Trim())
          $sp.Write($s.Trim() + "`n")
          Start-Sleep -Milliseconds 700
          Write-Output $sp.ReadExisting()
        }
        Clear-Content -LiteralPath $dosya
        $tamam = $true
        break
      }
    }
    catch { Write-Output ("{0}: {1}" -f $port, $_.Exception.Message) }
    finally { if ($sp.IsOpen) { $sp.Close() } }
  }
  if (-not $tamam) { Start-Sleep -Seconds 1 }
}
if ($tamam) { Write-Output "ISLEM BITTI" } else { Write-Output "AYAR YAPILMADI: robot bulunamadi." }
