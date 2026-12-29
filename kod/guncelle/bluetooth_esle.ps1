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
  public struct Cevap { [FieldOffset(0)] public ulong adres; [FieldOffset(8)] public int yontem; [FieldOffset(12)] public uint sayi; [FieldOffset(28)] public byte pinUz; [FieldOffset(44)] public byte ret; }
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
  public static string Gunluk = "";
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
    Gunluk += " [istek yontem=" + Marshal.ReadInt32(p, b) + " io=" + Marshal.ReadInt32(p, b + 4) + " gerek=" + Marshal.ReadInt32(p, b + 8) + (adr == hedef ? "" : " baska aygit") + "]";
    if (adr != hedef) return false;
    Cevap c = new Cevap(); c.adres = adr; c.yontem = Marshal.ReadInt32(p, b); c.sayi = (uint)Marshal.ReadInt32(p, b + 12); c.ret = 0;
    if (c.yontem == 1) { c.sayi = 0x34333231; c.pinUz = 4; }   // eski usul PIN: 1234
    uint k = BluetoothSendAuthenticationResponseEx(IntPtr.Zero, ref c);
    Gunluk += " [cevap " + k + "]"; return true;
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
# Windows 10/11'in yeni esleme yolu (Ayarlar ekraninin kullandigi)
$yeniYol = $false
try {
  $m = Join-Path $env:WINDIR "System32\WinMetadata"
  $fw = [System.Runtime.InteropServices.RuntimeEnvironment]::GetRuntimeDirectory()
  $prm = New-Object System.CodeDom.Compiler.CompilerParameters
  $prm.GenerateInMemory = $true
  $prm.TreatWarningsAsErrors = $false
  foreach ($r in "System.dll", "System.Core.dll", "$m\Windows.Devices.winmd", "$m\Windows.Foundation.winmd", (Join-Path $fw "System.Runtime.WindowsRuntime.dll"), (Join-Path $fw "System.Runtime.dll"), (Join-Path $fw "System.Runtime.InteropServices.WindowsRuntime.dll"), (Join-Path $fw "System.Threading.Tasks.dll")) { $null = $prm.ReferencedAssemblies.Add($r) }
  $kaynak = @"
using System;
using System.Threading;
using Windows.Foundation;
using Windows.Devices.Enumeration;
using Windows.Devices.Bluetooth;
using Windows.Devices.Radios;
public static class BtYeni {
  static bool Bekle(IAsyncInfo o, int ms) { for (int i = 0; i < ms / 50 && o.Status == AsyncStatus.Started; i++) Thread.Sleep(50); return o.Status == AsyncStatus.Completed; }
  public static string KapatAc() {   // Windows'un Bluetooth'unu kapatip acar (Ayarlar'daki dugme ile ayni)
    var o0 = Radio.RequestAccessAsync(); if (!Bekle(o0, 10000)) return "izin alinamadi";
    var o1 = Radio.GetRadiosAsync(); if (!Bekle(o1, 10000)) return "radyo listesi alinamadi";
    foreach (Radio x in o1.GetResults()) {
      if (x.Kind != RadioKind.Bluetooth) continue;
      var a = x.SetStateAsync(RadioState.Off); Bekle(a, 15000); string g = "kapat " + a.GetResults();
      Thread.Sleep(4000);
      var b = x.SetStateAsync(RadioState.On); Bekle(b, 15000); g += ", ac " + b.GetResults();
      Thread.Sleep(6000);
      return g + ", simdi " + x.State;
    }
    return "Bluetooth radyosu yok";
  }
  public static string Esle(ulong adr) {
    IAsyncOperation<BluetoothDevice> o1 = BluetoothDevice.FromBluetoothAddressAsync(adr);
    while (o1.Status == AsyncStatus.Started) Thread.Sleep(50);
    BluetoothDevice d = o1.GetResults();
    if (d == null) return "aygit acilamadi";
    DeviceInformationCustomPairing c = d.DeviceInformation.Pairing.Custom;
    string g = "eslesebilir=" + d.DeviceInformation.Pairing.CanPair + " eslesmis=" + d.DeviceInformation.Pairing.IsPaired;
    TypedEventHandler<DeviceInformationCustomPairing, DevicePairingRequestedEventArgs> h = delegate(DeviceInformationCustomPairing s, DevicePairingRequestedEventArgs a) {
      g += " istek=" + a.PairingKind;
      if (a.PairingKind == DevicePairingKinds.ProvidePin) a.Accept("1234"); else a.Accept();
    };
    c.PairingRequested += h;
    IAsyncOperation<DevicePairingResult> o2 = c.PairAsync(DevicePairingKinds.ConfirmOnly | DevicePairingKinds.ConfirmPinMatch | DevicePairingKinds.DisplayPin | DevicePairingKinds.ProvidePin, DevicePairingProtectionLevel.None);
    while (o2.Status == AsyncStatus.Started) Thread.Sleep(50);
    DevicePairingResult r = o2.GetResults();
    c.PairingRequested -= h;
    return g + " sonuc=" + r.Status;
  }
}
"@
  $cs = New-Object Microsoft.CSharp.CSharpCodeProvider
  $son = $cs.CompileAssemblyFromSource($prm, $kaynak)
  if ($son.Errors.HasErrors) { throw (($son.Errors | Select-Object -First 6 | ForEach-Object { "{0},{1} {2}" -f $_.Line, $_.Column, $_.ErrorText }) -join " | ") }
  $BtYeni = $son.CompiledAssembly.GetType("BtYeni")
  $yeniYol = $true
} catch { Yaz ("Yeni yol kurulamadi: {0}" -f $_.Exception.Message) }

function PortBul {
  $k = Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\BTHENUM' -Recurse -ErrorAction SilentlyContinue |
    Where-Object { $_.PSPath -match '00001101' -and $_.PSPath -match '9454C5D0' -and $_.PSChildName -eq 'Device Parameters' } |
    Get-ItemProperty -Name PortName -ErrorAction SilentlyContinue
  $acik = [System.IO.Ports.SerialPort]::GetPortNames()
  $k | Where-Object { $acik -contains $_.PortName } | Select-Object -First 1 -ExpandProperty PortName
}
function RobotYenile {   # robot USB'ye de takiliysa yeniden baslat: Wi-Fi agindaki telefonlar dussun
  $usb = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '(CP210|CH340|CH910).*\((COM\d+)\)' })
  if ($usb.Count -ne 1 -or $usb[0].Name -notmatch '\((COM\d+)\)') { return }
  try {
    $sp = New-Object System.IO.Ports.SerialPort $Matches[1], 115200, 'None', 8, 'One'
    $sp.DtrEnable = $false; $sp.RtsEnable = $true; $sp.Open(); Start-Sleep -Milliseconds 200; $sp.RtsEnable = $false
    Start-Sleep -Seconds 6
    Yaz ("  robot yeniden baslatildi: " + (($sp.ReadExisting() -split "`n" | Where-Object { $_ -match 'derleme|Bluetooth adi|UYARI' }) -join ' / '))
    $sp.Close()
  } catch { Yaz ("  yeniden baslatilamadi: {0}" -f $_.Exception.Message) }
}
function Aygitlar {
  Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match '9454C5D0' } | ForEach-Object { Yaz ("    aygit: {0} | {1} | hata {2}" -f $_.Name, $_.DeviceID, $_.ConfigManagerErrorCode) }
}
function Suruculer {
  Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match '^BTH\\|^USB.*' -and ($_.PNPClass -eq 'Bluetooth' -or $_.DeviceID -match '^BTH\\') } |
    ForEach-Object { Yaz ("    surucu: {0} | {1} | hata {2}" -f $_.Name, $_.DeviceID, $_.ConfigManagerErrorCode) }
}
function RfcommVar { [bool](Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match 'MS_RFCOMM' -and $_.ConfigManagerErrorCode -eq 0 }) }
function PortBekle($sn) { for ($i = 0; $i -lt $sn -and -not (PortBul); $i++) { Start-Sleep -Seconds 1 }; return [bool](PortBul) }
try {
  if (-not [Bt]::RadyoAc()) { Yaz "ESLEME YAPILMADI: Windows'ta Bluetooth kapali ya da yok."; return }
  $b = [Bt]::Bilgi($adres)
  Yaz ("Once: ad '{0}' eslesmis {1} hatirli {2} bagli {3} port '{4}'" -f $b.ad, $b.eslesmis, $b.hatirli, $b.bagli, (PortBul))
  Aygitlar
  Suruculer
  if ($yeniYol) { try { Yaz ("  Bluetooth kapat-ac: {0}" -f $BtYeni::KapatAc()) } catch { Yaz ("  kapat-ac hatasi: {0}" -f $_.Exception.Message) } ; Suruculer; $null = [Bt]::RadyoAc() }
  $b = [Bt]::Bilgi($adres)
  if (PortBul) { Yaz ("ESLEME TAMAM, port {0}" -f (PortBul)); return }
  for ($d = 1; $d -le 3; $d++) {
    if (-not $b.eslesmis) {
      RobotYenile
      Yaz ("Deneme {0}: robot araniyor, bulundu: {1}" -f $d, [Bt]::Tara($adres, 3))
      if ($yeniYol) { try { Yaz ("  yeni yol: {0}" -f $BtYeni::Esle($adres)) } catch { Yaz ("  yeni yol hatasi: {0}" -f $_.Exception.Message) } }
      $b = [Bt]::Bilgi($adres)
      if (-not $b.eslesmis) { Yaz ("  eski yol: {0} {1}" -f [Bt]::Esle($adres), [Bt]::Gunluk); [Bt]::Gunluk = ""; $b = [Bt]::Bilgi($adres) }
      Yaz ("  eslesmis {0}" -f $b.eslesmis)
      if (-not $b.eslesmis) { continue }
      if (PortBekle 12) { Yaz ("ESLEME TAMAM, port {0}" -f (PortBul)); return }
    }
    Yaz ("  seri hizmet kapat {0}" -f [Bt]::SeriPort($adres, $false))
    Start-Sleep -Seconds 2
    Yaz ("  seri hizmet ac {0}" -f [Bt]::SeriPort($adres, $true))
    if (PortBekle 15) { Yaz ("ESLEME TAMAM, port {0}" -f (PortBul)); return }
    Aygitlar
    Yaz ("  kayit silinip yeniden denenecek: {0}" -f [Bt]::Sil($adres))
    Start-Sleep -Seconds 3
    $b = [Bt]::Bilgi($adres)
  }
  Yaz ("ESLEME YAPILMADI: eslesmis {0}, bagli {1}" -f $b.eslesmis, $b.bagli)
}
catch { Yaz ("ESLEME YAPILMADI: {0}" -f $_.Exception.Message) }
finally { Yaz "ISLEM BITTI" }
