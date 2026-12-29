# Robotu Windows'a klasik Bluetooth seri port (COM) olarak eslestirir. Ayarlar ekrani bazen yalniz BLE olarak
# eslestiriyor, o zaman COM portu cikmiyor. Yalniz asagidaki adrese dokunur.
$adres = [uint64]0x9454C5D098FA
$log = Join-Path $PSScriptRoot "son_esleme.log"
Set-Content -LiteralPath $log -Value ("Basladi {0}" -f (Get-Date)) -Encoding UTF8
function Yaz($m) { Write-Host $m; Add-Content -LiteralPath $log -Value $m -Encoding UTF8 }
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class Bt {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
  public struct Aygit {
    public uint boyut; public ulong adres; public uint sinif;
    public int bagli; public int hatirli; public int eslesmis;
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 8)] public ushort[] gorulme;
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 8)] public ushort[] kullanma;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 248)] public string ad;
  }
  [StructLayout(LayoutKind.Sequential)]
  public struct Arama { public uint boyut; public int eslesmis; public int hatirli; public int bilinmeyen; public int bagli; public int tara; public byte sure; public IntPtr radyo; }
  [StructLayout(LayoutKind.Explicit, Size = 48)]
  public struct Cevap { [FieldOffset(0)] public ulong adres; [FieldOffset(8)] public int yontem; [FieldOffset(12)] public uint sayi; [FieldOffset(44)] public byte ret; }
  [StructLayout(LayoutKind.Sequential)] struct RadyoAra { public uint boyut; }
  delegate bool Geri(IntPtr prm, IntPtr p);
  [DllImport("bthprops.cpl", SetLastError = true)] static extern IntPtr BluetoothFindFirstRadio(ref RadyoAra p, out IntPtr radyo);
  [DllImport("bthprops.cpl", CharSet = CharSet.Unicode)] static extern uint BluetoothGetDeviceInfo(IntPtr r, ref Aygit a);
  [DllImport("bthprops.cpl", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr BluetoothFindFirstDevice(ref Arama s, ref Aygit a);
  [DllImport("bthprops.cpl", CharSet = CharSet.Unicode)] static extern bool BluetoothFindNextDevice(IntPtr h, ref Aygit a);
  [DllImport("bthprops.cpl")] static extern bool BluetoothFindDeviceClose(IntPtr h);
  [DllImport("bthprops.cpl", CharSet = CharSet.Unicode)] static extern uint BluetoothAuthenticateDeviceEx(IntPtr hwnd, IntPtr r, ref Aygit a, IntPtr oob, int gerek);
  [DllImport("bthprops.cpl", CharSet = CharSet.Unicode)] static extern uint BluetoothRegisterForAuthenticationEx(ref Aygit a, out IntPtr h, Geri g, IntPtr p);
  [DllImport("bthprops.cpl")] static extern bool BluetoothUnregisterAuthentication(IntPtr h);
  [DllImport("bthprops.cpl")] static extern uint BluetoothSendAuthenticationResponseEx(IntPtr r, ref Cevap c);
  [DllImport("bthprops.cpl", CharSet = CharSet.Unicode)] static extern uint BluetoothSetServiceState(IntPtr r, ref Aygit a, ref Guid g, uint bayrak);
  [DllImport("bthprops.cpl")] static extern uint BluetoothRemoveDevice(ref ulong adres);
  static IntPtr radyo = IntPtr.Zero; static Geri tut; static ulong hedef;
  static Aygit Bos() { Aygit a = new Aygit(); a.boyut = (uint)Marshal.SizeOf(typeof(Aygit)); a.gorulme = new ushort[8]; a.kullanma = new ushort[8]; a.ad = ""; return a; }
  public static bool RadyoAc() { RadyoAra p = new RadyoAra(); p.boyut = 4; IntPtr h = BluetoothFindFirstRadio(ref p, out radyo); return h != IntPtr.Zero; }
  public static Aygit Bilgi(ulong adr) { Aygit a = Bos(); a.adres = adr; BluetoothGetDeviceInfo(radyo, ref a); return a; }
  public static bool Tara(ulong adr, byte sure) {
    Arama s = new Arama(); s.boyut = (uint)Marshal.SizeOf(typeof(Arama)); s.eslesmis = s.hatirli = s.bilinmeyen = s.bagli = 1; s.tara = 1; s.sure = sure; s.radyo = radyo;
    Aygit a = Bos(); IntPtr h = BluetoothFindFirstDevice(ref s, ref a); if (h == IntPtr.Zero) return false;
    bool v = false; do { if (a.adres == adr) v = true; } while (BluetoothFindNextDevice(h, ref a)); BluetoothFindDeviceClose(h); return v;
  }
  static bool Onay(IntPtr prm, IntPtr p) {
    int b = Marshal.SizeOf(typeof(Aygit));
    ulong adr = (ulong)Marshal.ReadInt64(p, 8);
    if (adr != hedef) return false;
    Cevap c = new Cevap(); c.adres = adr; c.yontem = Marshal.ReadInt32(p, b); c.sayi = (uint)Marshal.ReadInt32(p, b + 12); c.ret = 0;
    BluetoothSendAuthenticationResponseEx(radyo, ref c); return true;
  }
  public static uint Esle(ulong adr) {
    hedef = adr; Aygit a = Bilgi(adr); tut = new Geri(Onay); IntPtr h;
    uint r = BluetoothRegisterForAuthenticationEx(ref a, out h, tut, IntPtr.Zero); if (r != 0) return r;
    r = BluetoothAuthenticateDeviceEx(IntPtr.Zero, radyo, ref a, IntPtr.Zero, 0); BluetoothUnregisterAuthentication(h); return r;
  }
  public static uint SeriPort(ulong adr, bool ac) { Aygit a = Bilgi(adr); Guid g = new Guid("00001101-0000-1000-8000-00805F9B34FB"); return BluetoothSetServiceState(radyo, ref a, ref g, ac ? 1u : 0u); }
  public static uint Sil(ulong adr) { return BluetoothRemoveDevice(ref adr); }
}
"@
function PortBul {
  $k = Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\BTHENUM' -Recurse -ErrorAction SilentlyContinue |
    Where-Object { $_.PSPath -match '00001101' -and $_.PSPath -match '9454C5D0' -and $_.PSChildName -eq 'Device Parameters' } |
    Get-ItemProperty -Name PortName -ErrorAction SilentlyContinue
  $acik = [System.IO.Ports.SerialPort]::GetPortNames()
  $k | Where-Object { $acik -contains $_.PortName } | Select-Object -First 1 -ExpandProperty PortName
}
try {
  if (-not [Bt]::RadyoAc()) { Yaz "ESLEME YAPILMADI: Windows'ta Bluetooth kapali ya da yok."; return }
  $b = [Bt]::Bilgi($adres)
  Yaz ("Once: ad '{0}' eslesmis {1} hatirli {2} bagli {3} port '{4}'" -f $b.ad, $b.eslesmis, $b.hatirli, $b.bagli, (PortBul))
  if (PortBul) { Yaz ("ESLEME TAMAM, port {0}" -f (PortBul)); return }
  for ($d = 1; $d -le 3; $d++) {
    Yaz ("Deneme {0}: robot araniyor..." -f $d)
    Yaz ("  bulundu: {0}" -f [Bt]::Tara($adres, 8))
    $b = [Bt]::Bilgi($adres)
    if (-not $b.eslesmis) { Yaz ("  esleme sonucu: {0}" -f [Bt]::Esle($adres)) }
    Yaz ("  seri port sonucu: {0}" -f [Bt]::SeriPort($adres, $true))
    for ($i = 0; $i -lt 10 -and -not (PortBul); $i++) { Start-Sleep -Seconds 1 }
    if (PortBul) { Yaz ("ESLEME TAMAM, port {0}" -f (PortBul)); return }
    if ($d -eq 2) { Yaz ("  eski kayit siliniyor: {0}" -f [Bt]::Sil($adres)); Start-Sleep -Seconds 2 }
  }
  $b = [Bt]::Bilgi($adres)
  Yaz ("ESLEME YAPILMADI: eslesmis {0}, bagli {1}" -f $b.eslesmis, $b.bagli)
}
catch { Yaz ("ESLEME YAPILMADI: {0}" -f $_.Exception.Message) }
finally { Yaz "ISLEM BITTI" }
