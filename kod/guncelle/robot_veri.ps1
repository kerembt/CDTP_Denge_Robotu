# Robotun Bluetooth ciktisini son_veri.log dosyasina yazar. COM portu gerekmez, kopunca kendisi yeniden baglanir.
# komut.txt dosyasina yazilan satirlari robota gonderir. "!yukle" satiri derlenmis yazilimi Bluetooth'tan yukler.
$adres = [uint64]0x9454C5D098FA      # robot kartinin Bluetooth adresi (denge_43)
$log = Join-Path $PSScriptRoot "son_veri.log"
$kom = Join-Path $PSScriptRoot "komut.txt"
Set-Content -LiteralPath $log -Value ("Basladi {0}" -f (Get-Date)) -Encoding UTF8
if (Test-Path $kom) { Clear-Content $kom }
function Yaz($m) { Write-Host $m; for ($i = 0; $i -lt 5; $i++) { try { Add-Content -LiteralPath $log -Value $m -Encoding UTF8 -ErrorAction Stop; break } catch { Start-Sleep -Milliseconds 50 } } }

# Eski kayit programi ya da bu programin onceki kopyasi aciksa kapat: robot tek baglanti kabul eder
Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" |
  Where-Object { $_.ProcessId -ne $PID -and $_.CommandLine -match 'guncelle\\robot_(kayit|veri)\.ps1' } |
  ForEach-Object { Yaz ("Onceki kayit penceresi kapatildi ({0})" -f $_.ProcessId); Stop-Process -Id $_.ProcessId -Force }

Add-Type -TypeDefinition @"
using System;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;
public class BtUc : EndPoint {
  ulong adr; Guid hizmet; uint kanal;
  public BtUc(ulong a, Guid h, uint k) { adr = a; hizmet = h; kanal = k; }
  public override AddressFamily AddressFamily { get { return (AddressFamily)32; } }
  public override SocketAddress Serialize() {
    SocketAddress s = new SocketAddress((AddressFamily)32, 30);
    byte[] a = BitConverter.GetBytes(adr), g = hizmet.ToByteArray(), k = BitConverter.GetBytes(kanal);
    for (int i = 0; i < 8; i++) s[2 + i] = a[i];
    for (int i = 0; i < 16; i++) s[10 + i] = g[i];
    for (int i = 0; i < 4; i++) s[26 + i] = k[i];
    return s;
  }
  public override EndPoint Create(SocketAddress s) { return this; }
}
public class BtHat {
  Socket s; byte[] t = new byte[8192]; StringBuilder kalan = new StringBuilder();
  public void Baglan(ulong adr, uint kanal) {
    s = new Socket((AddressFamily)32, SocketType.Stream, (ProtocolType)3);
    s.Connect(new BtUc(adr, kanal == 0 ? new Guid("00001101-0000-1000-8000-00805F9B34FB") : Guid.Empty, kanal));
    s.SendTimeout = 8000;
  }
  public string Oku() {   // gelen her sey; baglanti kapandiysa hata
    if (kalan.Length > 0) { string x = kalan.ToString(); kalan.Length = 0; return x; }
    if (!s.Poll(150000, SelectMode.SelectRead)) return "";
    int n = s.Receive(t); if (n == 0) throw new Exception("robot baglantiyi kapatti");
    return Encoding.ASCII.GetString(t, 0, n);
  }
  public string Satir(int ms) {   // tek satir bekler
    DateTime son = DateTime.UtcNow.AddMilliseconds(ms);
    while (true) {
      string b = kalan.ToString(); int i = b.IndexOf('\n');
      if (i >= 0) { kalan.Remove(0, i + 1); return b.Substring(0, i).Trim(); }
      if (DateTime.UtcNow > son) throw new Exception("robot cevap vermedi");
      if (!s.Poll(100000, SelectMode.SelectRead)) continue;
      int n = s.Receive(t); if (n == 0) throw new Exception("robot baglantiyi kapatti");
      kalan.Append(Encoding.ASCII.GetString(t, 0, n));
    }
  }
  public void Yolla(byte[] v, int bas, int n) { while (n > 0) { int k = s.Send(v, bas, n, SocketFlags.None); bas += k; n -= k; } }
  public void Yolla(string m) { byte[] b = Encoding.ASCII.GetBytes(m); Yolla(b, 0, b.Length); }
  public void Kapat() { if (s != null) { try { s.Close(); } catch { } s = null; } }
}
"@

function Yukle($h) {
  $f = Get-ChildItem -Path (Join-Path (Split-Path -Parent $PSScriptRoot) "denge_robotu\build") -Recurse -Filter "denge_robotu.ino.bin" | Sort-Object LastWriteTime -Descending | Select-Object -First 1
  $veri = [IO.File]::ReadAllBytes($f.FullName)
  $md5 = (Get-FileHash -Algorithm MD5 $f.FullName).Hash.ToLower()
  Yaz ("YUKLEME basliyor: {0} bayt, {1}" -f $veri.Length, $md5)
  $null = $h.Oku()
  $h.Yolla("guncelle $($veri.Length) $md5`n")
  function Bekle($on) { while ($true) { $s = $h.Satir(20000); if ($s -like "OTA HATA*") { throw $s }; if ($s -like "$on*") { return $s }; if ($s) { Yaz ("  " + $s) } } }
  $null = Bekle "OTA HAZIR"
  $g = 0; $yz = 0; $bas = Get-Date
  while ($g -lt $veri.Length) {
    $n = [Math]::Min(480, $veri.Length - $g)
    $h.Yolla($veri, $g, $n)
    $g += $n
    $ok = Bekle "OTA OK"
    if ($ok -ne "OTA OK $g") { throw "sira hatasi: $ok" }
    $y = [int][Math]::Floor(100 * $g / $veri.Length)
    if ($y -ge $yz + 10) { $yz = $y; Yaz ("YUKLEME %{0}" -f $y) }
  }
  $null = Bekle "OTA BITTI"
  Yaz ("YUKLEME BASARILI, {0:N0} saniye. Robot yeniden basliyor." -f ((Get-Date) - $bas).TotalSeconds)
}

$kanal = 0   # 0: robota sor; olmazsa bilinen kanallar denenir
while ($true) {
  $h = New-Object BtHat
  try {
    $h.Baglan($adres, [uint32]$kanal)
    Yaz ("[{0:HH:mm:ss}] BAGLANDI (kanal {1})" -f (Get-Date), $kanal)
    $h.Yolla("durum`n")
    $sonVeri = Get-Date; $soruldu = $false
    while ($true) {
      $m = $h.Oku()
      if ($m) { $sonVeri = Get-Date; $soruldu = $false; Yaz ("[{0:HH:mm:ss}] {1}" -f (Get-Date), $m.TrimEnd()) }
      if ((Test-Path $kom) -and (Get-Item $kom).Length -gt 0) {
        $satirlar = @(Get-Content $kom)
        Clear-Content $kom
        foreach ($s in $satirlar) {
          if ($s.Trim() -eq "!yukle") { Yukle $h; throw "yukleme bitti, yeniden baglaniliyor" }
          elseif ($s.Trim()) { Yaz ("> " + $s.Trim()); $h.Yolla($s.Trim() + "`n"); Start-Sleep -Milliseconds 300 }
        }
      }
      $sn = ((Get-Date) - $sonVeri).TotalSeconds
      if ($sn -gt 15 -and -not $soruldu) { $h.Yolla("durum`n"); $soruldu = $true }
      if ($sn -gt 25) { throw "10 saniyedir cevap yok" }
    }
  }
  catch {
    $e = $_.Exception; while ($e.InnerException) { $e = $e.InnerException }
    Yaz ("[{0:HH:mm:ss}] KOPTU (kanal {1}): {2}" -f (Get-Date), $kanal, $e.Message)
    if ($e -is [System.Net.Sockets.SocketException]) { $kanal = ($kanal + 1) % 4 }
  }
  finally { $h.Kapat() }
  Start-Sleep -Seconds 2
}
