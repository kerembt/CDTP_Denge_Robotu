// Otonom yanaşma: şarj istasyonunu IR ile bulup kontaklara yaklaşma (şartname Ö3).
// Arduino IDE bu dosyayı denge_robotu.ino'nun arkasına ekler; oradaki değişkenleri kullanır.
//
// Alıcılar sinyalin gücünü değil, yalnız görüp görmediğini bildirir. Bu yüzden "sol ve sağ eşit" tek bir yön
// değil, bir ARALIKTIR. Robot bu aralığın iki kenarını enkoderle ölçer ve tam ORTASINA döner.
//
// Robot dengedeyken "yanas" komutuyla başlar. Adımlar:
//   ARA     : istasyonu görene kadar döner, gören tarafa yönelir. İki yan da görüyorsa önce aralığın dışına çıkar.
//             Yerinde döner, ilerlemez. Zayıf sinyali (duvardan yansıma) saymaz; bir turda güçlü sinyal bulamazsa
//             en çok paketin geldiği yönü seçer.
//   OLC     : aralığın bir ucundan öbürüne yavaşça döner, iki kenarın yönünü kaydeder.
//   DON     : aralığın ortasına (+ eksen ayarı) döner ve kısa süre bekler.
//   YAKLAS  : yönü enkoderle koruyarak yn_hiz ile ilerler.
//
// İki yöntem var, "yn_v7" ayarı ilkini seçer:
//   V7 (yn_v7 = 1): önce yerinde 360 derece dönüp IR haritası çıkarır, durarak 2 s paket sayar, sol ve sağı
//     dengeler. Üç alıcı birlikte görmeden ilerlemez. Hizalanamazsa ya da 60 s'de yaklaşmaya geçemezse robot
//     kendiliğinden kenar yöntemine geçer (dar görüşte üç alıcı hiçbir zaman birlikte görmeyebilir).
//   Kenar yöntemi (yn_v7 = 0): yukarıdaki ARA, OLC, DON, YAKLAS adımları. "yanas kalib" hep bunu kullanır,
//     eksen ayarı da yalnız bu yöntemde geçerlidir.
//
//   YERLESTI: şarj kontaklarında gerilim görülünce (sarjda) durur.
//   YASLAN  : istasyona yn_yasla derece eğilir, sonra motorların enerjisi kesilir (durum SARJDA, yn_kapat = 1).
//     Robot istasyondan çekilirse motorlar kapalı kalır. Eldivenle istasyonun ters yönüne 1 s komut ya da "cik"
//     robotu yumuşakça doğrultup uzaklaştırır.
// Eldiven açıkken de çalışır: DUR yok sayılır, 0.5 s süren hareket komutu iptal eder.
// yn_oto > 0 ise robot dengede, IR görünür ve o kadar saniye hareketsizken yanaşma kendiliğinden başlar.
// Güvenlik: sinyal kaybolursa durur ve tekrar arar; istasyona dayanıp ilerleyemezse, en uzun yol gidilirse ya da
// yn_sure dolarsa durur; eldiven/telefon komutu gelirse ve robot dengeden çıkarsa yanaşma iptal olur.
//
// Komutlar:
//   yanas               istasyona yanaş (yöntem: yn_v7 ayarı)
//   yanas dur           iptal et, dengede kal
//   yanas kalib         eksen kalibrasyonu: robotu önce tam istasyona çevir, sonra yaz. Sonuç kalıcı kaydedilir.
//   yanas eksen         kayıtlı eksen ayarını göster
//   yanas eksen <der>   eksen ayarını elle gir (+ sola, - sağa), kalıcı kaydedilir
//   cik                 istasyondan yn_cik_m kadar uzaklaş
#include <Preferences.h>

const uint8_t Y_YOK = 0, Y_ARA = 1, Y_OLC = 2, Y_DON = 3, Y_YAKLAS = 4, Y_YERLESTI = 5, Y_YASLAN = 6,
              Y_CEK = 7, Y_GERI = 8, Y_KONUM = 9, Y_BIRAK = 10, Y_CIKIS = 11;
const char* Y_AD[] = {"YOK", "ARA", "OLC", "DON", "YAKLAS", "YERLESTI", "YASLAN", "CEK", "GERI", "KONUM", "BIRAK", "CIKIS"};

// ---------------- Sabitler ----------------
// Verici saniyede ~4 paket yollar; doğrudan gören alıcı bunların çoğunu, duvardan yansıyanı gören azını alır.
// Bir alıcı Y_GORUR_MS içinde yAc paket alınca "görüyor" olur, yAc - Y_KAPA_FARK'ın altına düşünce "görmüyor" olur.
// Böylece zayıf yansıma istasyon sanılmaz. Bütün bir turda bu kadar güçlü sinyal çıkmazsa (paketler kaçıyor ya da
// verici seyrek yolluyor) en çok paketin geldiği yön seçilir ve eşik ona göre düşürülür (yEnGucluYon).
const uint32_t Y_GORUR_MS = 2000;
const uint8_t Y_AC = 5, Y_AC_MIN = 2, Y_KAPA_FARK = 2;
const uint32_t Y_EMIN_MS = 1200;     // yalnız bir yan görüyorsa ölçmeden önce bu kadar emin ol (dönerken)
const uint32_t Y_OTURMA_MS = 1200;   // hedef yöne dönünce bekleme: iki alıcıya da taze paket gelsin
const uint32_t Y_KAYIP_DUR_MS = 1500;   // yaklaşırken sinyal bu kadar kesilirse dur
const uint32_t Y_KAYIP_ARA_MS = 3500;   // bu kadar kesilirse yeniden ara
const uint32_t Y_BOS_YON_MS = 2500;     // dönülen yönde bu kadar bekleyince sinyal yoksa yeniden ara
const uint32_t Y_DAYANMA_MS = 4000;     // bu sürede beklenen yolun dörtte biri gidilmediyse "dayandı"
const float Y_TOLERANS = 3.0f;       // derece: hedef yöne geldi sayılır
const uint8_t Y_PAKET_PENCERE = 8; // 8 x 250 ms, yaklaşık 2 saniye
const uint8_t Y_PAKET_FARK = 2;    // iki geçerli paketten küçük farkı gürültü say
const float Y_DUZELT = 3.0f;         // derece: tek alıcı görüyorsa bir seferde düzeltme
const uint8_t Y_DUZELT_MAX = 8;      // ilerlemeden art arda bu kadar düzeltme olursa yeniden ölç
const uint8_t Y_DENEME_MAX = 5;      // en fazla ölçüm sayısı
const float Y_TARAMA_MAX = 200.0f;   // derece: tek yönde en uzun ölçüm dönüşü
const float Y_BOSLUK_MAX = 130.0f;    // derece: bir yan bıraktıktan sonra öbürünü en fazla bu kadar ara
const float Y_ARAMA_MAX = 390.0f;    // derece: güçlü sinyal bulunamadan en fazla dönüş (bir turdan biraz fazla)
const float Y_YOL_MAX = 2.0f;        // m: bir yanaşmada en uzun yol
const float Y_EKSEN_MAX = 45.0f;     // derece

// ---------------- Durum ----------------
uint8_t yDurum = Y_YOK;
uint32_t yBaslangicMs = 0, yDurumMs = 0, yPencereMs = 0, yLogMs = 0, yKontakMs = 0, yOturmaMs = 0, yDayanMs = 0, ySinyalMs = 0;
float ySol = 0, yOrta = 0, ySag = 0;           // paket/s, yumuşatılmış (yalnız ekrana yazmak için)
uint16_t yTopSol = 0, yTopOrta = 0, yTopSag = 0;
uint16_t yPaketPencere[3][Y_PAKET_PENCERE] = {};
uint8_t yPaketIndex = 0, yPaketDolu = 0;
uint16_t yPaketToplam[3] = {}; // fiziksel sıra: sol, orta, sağ
uint32_t yV4SonPaket[3] = {};
const uint32_t Y_V4_TAZE_MS = 850; // 4 paket/s için yaklaşık üç kaçan paket
const uint8_t Y_V4_MIN = 3;       // 2 s içinde her alıcıda en az 3 geçerli paket
// Yaklaşırken eşikler başlangıçtakinden gevşek: tek tük kaçan paket robotu durdurup baştan ölçtürmesin
const uint32_t Y_V7_SUR_TAZE_MS = 1600;
const uint8_t Y_V7_SUR_MIN = 2, Y_V7_SUR_FARK = 3;
const uint32_t Y_V7_SURE_MS = 60000;   // bu sürede yaklaşmaya geçemezse kenar yöntemi
bool yV7Kip = true;                    // bu yanaşmada V7 mi çalışıyor
const float Y_V4_TOL = 0.7f; // ince hizalamada enkoder hedef toleransı
const uint8_t Y_V4_ADIM_MAX = 18;
uint8_t yV4Adim = 0, yV4Sonda = 0;
float yV4SondaBaz = 0;
// V6: adaptif kazanç + iki yön arasındaki gerçek enkoder açısı sınırları.
float yV5Kazanc = 1.0f;
int8_t yV5OncekiTaraf = 0;
bool yV6AltVar = false, yV6UstVar = false;
float yV6Alt = 0, yV6Ust = 0;
// V7: enkoder yönüne bağlı 36 x 10 derece, üç kanallı tarama haritası.
const uint8_t Y_V7_DILIM = 36;
float yV7Sure[Y_V7_DILIM] = {};
uint16_t yV7Paket[3][Y_V7_DILIM] = {};
float yV7BasYon = 0;
uint32_t yV7SonMs = 0;
int8_t yV7DonYon = 1;
bool yV7IlkTarama = true;
uint8_t yV7Tur = 0;
void yV5Sifirla() {
  yV5Kazanc = 1.0f;
  yV5OncekiTaraf = 0;
  yV6AltVar = yV6UstVar = false;
}
void yPaketSifirla() {
  for (uint8_t i = 0; i < 3; i++) {
    yPaketToplam[i] = 0;
    for (uint8_t j = 0; j < Y_PAKET_PENCERE; j++) yPaketPencere[i][j] = 0;
  }
  yPaketIndex = yPaketDolu = 0;
  for (uint8_t i = 0; i < 3; i++) yV4SonPaket[i] = 0;
}
void yPaketPencereEkle(uint16_t sol, uint16_t orta, uint16_t sag) {
  const uint16_t adet[3] = {sol, orta, sag};
  for (uint8_t i = 0; i < 3; i++) {
    yPaketToplam[i] -= yPaketPencere[i][yPaketIndex];
    yPaketPencere[i][yPaketIndex] = adet[i];
    yPaketToplam[i] += adet[i];
  }
  yPaketIndex = (yPaketIndex + 1) % Y_PAKET_PENCERE;
  if (yPaketDolu < Y_PAKET_PENCERE) ++yPaketDolu;
}
// Yan alıcılar: [0] = istasyon solda görünür, [1] = istasyon sağda görünür (yn_ters uygulanmış hali)
const uint8_t Y_ORTA = 2;                      // [2] = orta alıcı
uint32_t yanMs[3][Y_AC] = {};                  // son paketlerin zamanı ([0] en yeni), 0 = gelmedi
float yanPaketYon[3][Y_AC] = {};               // o paketler gelirken robotun yönü
bool yanGorur[3] = {false, false, false};      // alıcı istasyonu görüyor mu
float yanIlkYon[3] = {0, 0, 0}, yanSonYon[3] = {0, 0, 0};   // görmeye başladığı ve son gördüğü yön
uint8_t yAc = Y_AC;
// Yön haritası: robot dönerken her 10 derecelik dilimde geçen süre ve gelen paketler
const uint8_t Y_DILIM = 36;
float yHarSure[Y_DILIM];                       // s
uint16_t yHarPaket[2][Y_DILIM];
uint32_t yHarMs = 0;
float yAraBas = 0;                             // aramanın başladığı yön (ölçüm denemeleri bunu değiştirmez)
float yBasYon = 0;                             // bulunulan adımın başladığı yön
int8_t yYon = 1;                               // dönüş yönü: + sola
uint8_t yIlk = 0;                              // ölçümde önce gören yan (dönülen taraftaki)
bool yKenarVar = false;                        // öbür yanın görmeye başladığı kenar ölçüldü mü
float yKenar = 0, yGenis = 0, yHedef = 0;      // kenar yönü, ortak görüş genişliği (- ise boşluk), hedef yön
uint8_t yDuzeltme = 0, yDeneme = 0;
float yYolBas = 0, yDayanYol = 0, yDuzeltYol = 0;   // m
bool yKalibre = false;
float yKalYon = 0;                             // kalibrasyon başındaki (doğru çevrilmiş) yön
float yEksen = 0;                              // derece, + sola
bool yEksenOkundu = false;

// İstasyona yaslanma, motor kesme ve ayrılma
// Denge robotu istasyona değince yaklaşık 1 cm geri seker, kontak kısa kısa gelir. Bu yüzden kesintisiz kontak
// beklenmez: ilk dokunuşta istasyona doğru eğilir, gövde dayanıp durunca kontak kalıcı olur.
const float Y_DEGME_V = 2.0f;        // V: kısa dokunuş (süzgeçli ölçüm tam 5 V'a çıkamadan kopabilir)
const uint32_t Y_YASLAN_MS = 1500;   // hedef eğime bu sürede gidilir
const uint32_t Y_DURDU_MS = 600;     // eğik ve hareketsiz bu kadar kalırsa istasyona dayanmıştır
const uint32_t Y_DURDU_KONTAKSIZ_MS = 1500;  // şarj gerilimi görünmüyorsa daha uzun bekle
// Çarpma algılama: şarj ölçümü olmasa da robot, ilerlerken hızının kesilmesinden istasyona değdiğini anlar.
const uint32_t Y_CARPMA_MS = 700;    // hız bu kadar süre düşük kalırsa istasyona değmiştir
const float Y_SAPMA_MAX = 50.0f;     // derece: ilerlerken toplam düzeltme bundan büyükse yeniden ölç
float yHizOrt = 0, yYakHedef = 0;
bool ySeyir = false;
uint32_t yCarpMs = 0, yDuzMs = 0, ySapMs = 0;

// Pine oturma: motorlar ancak pin tutunca kesilir. Tuttuğu şarj geriliminden ya da çekme denemesinden anlaşılır.
// Tutmadıysa robot istasyonun yüzüne paralel hale gelir (yüzün yönü böylece ölçülür), geri çekilir, pinin
// karşısına geçer ve dik olarak yeniden yanaşır.
const float Y_CEK_EGIM = 1.0f;          // derece: çekme denemesinde geriye en büyük eğim
const uint32_t Y_CEK_MS = 3000;         // çekme denemesinin süresi
const float Y_CEK_YOL = 0.015f;         // m: bundan fazla geri gelebildiyse pin tutmuyor
const float Y_PARALEL_HIZ = 0.12f;      // tur/s fark: istasyon yüzüne paralel olurken dönüş
const float Y_PARALEL_MAX = 40.0f;      // derece: bu kadar döndüyse öbür köşe istasyonun dışında
const float Y_GERI_YOL = 0.20f;         // m: tutmayınca geri çekilme
const float Y_ON = 0.045f;              // m: teker ekseninden robotun ön yüzüne
const uint8_t Y_OTUR_MAX = 2;          // en fazla oturma denemesi
const float Y_DESEN[] = {0.0f, 0.012f, -0.012f, 0.024f, -0.024f};   // m: tutmazsa denenecek yana kaymalar
const uint8_t Y_DESEN_ADET = 5;
bool yYerVar = false;
float yYerX = 0, yYerY = 0;
const float Y_YER_KP = 1.0f;            // 1/s, tararken yerinde tutma
float yPx = 0, yPy = 0, yPoSol = 0, yPoSag = 0;     // yanaşma başından beri konum, m (enkoderden)
float yCx = 0, yCy = 0;                             // istasyona değdiği konum
bool yNorVar = false, yElVar = false, yDuz = false, yTuttu = false, yParBitti = true;
float yNor = 0, yEl = 0, yKonHedef = 0;             // yüze dik yön (derece), pinin ve hedefin yan konumu (m)
int8_t yParYon = 0;
float yYasYon = 0, yParSonYon = 0, yCekYol = 0;
uint32_t yParMs = 0;
uint8_t yParFaz = 0, yParSay = 0;
float yEnIleri = 0;        // m: yaklaşırken varılan en ileri nokta (istasyonun önü)
uint32_t yIleriMs = 0;      // son 1 cm ilerlediği an
uint32_t yDarbeMs = 0;      // yaklaşırken gövdenin son sarsıldığı an, 0: hiç
float yIleriYol = 0;        // m: o andaki yol
float yYakYol = 0;         // m: yaklaşmanın başladığı yer
int8_t yOrtala = 0;        // yaklaşırken ortalama dönüşünün yönü (0: yok)
// Yana kaçıklık ölçümü. Yan alıcılar 3 cm aralıklı ve görüş kenarları sabit açılı olduğu için istasyonun dibinde
// ikisi de vericiyi kaybeder. Verici ortadaysa aynı anda, bir yandaysa ters yandaki alıcı daha erken kaybeder.
// Kaybettikleri yerler ile değilen yer arasındaki yoldan robotun kaç cm yanda kaldığı hesaplanır.
const float Y_ALICI_YAN = 0.030f;    // m: yan alıcının ortaya uzaklığı
const float Y_YAN_TAMAM = 0.008f;    // m: bundan az kaçıklık kabul
const float Y_YAN_DUR = 0.018f;      // m: dayalı dururken bir yan alıcı susuyorsa en az bu kadar kay
const float Y_YAN_AZ = 0.013f;       // m: bir yan zayıfsa kayma
const uint8_t Y_YAN_MAX = 7;         // en fazla yana düzeltme
const float Y_YAN_YOL = 0.08f;       // m: giderken bir yan bu kadar yol boyunca susarsa istasyon öbür yandadır
float yPktYol[2] = {0, 0};           // her yanın son paketi geldiğinde gidilen yol
float yKenarTan = 0.78f;             // görüş kenarının tanjantı (son sağlam ölçümden)
uint8_t yYanDeneme = 0;
float yNisan = 0;          // derece: pine göre düzeltilmiş gidiş yönü
// Değince bırakma: istasyona değdiği an motorların enerjisi kesilir, gövde kendi ağırlığıyla istasyona yaslanır.
// Motorlar çalışırken dengede kalmaya çalışan robot, duvara değince kendini geriye atıyordu.
const uint32_t Y_BIRAK_MS = 1200;    // bu kadar süre dayalı ve hareketsizse yerleşmiştir
const float Y_BIRAK_ON = 25.0f;      // derece: öne bundan fazla yattıysa önünde istasyon yok
// Yanaşırken robot en çok yn_hiz ile gider. İstasyona dayanmışken denge kontrolü tekerlere tam güç verip robotu
// fırlatıyordu: tekerler bu hızı aşarsa ya da güç uzun süre yüksek kalırsa motorlar hemen bırakılır.
const float Y_KACMA_HIZ = 1.3f;      // tur/s
const float Y_KACMA_GUC = 0.55f;     // 0..1
const float Y_BIRAK_ARKA = -5.0f;    // derece: geriye düşüyorsa motorları geri aç
uint8_t yDegSay = 0;
const float Y_CARPMA_DON = 30.0f;    // derece/s
const float Y_SERT_HIZ = 0.28f;      // tur/s: bundan hızlı çarptıysa motor kesilmez, gövde geri savruluyor
const float Y_DARBE_DON = 22.0f;     // derece/s
uint32_t yPilMs = 0;
uint8_t yPilSay = 0;
// Pinler tuttu mu: motorlar kapalı, robot dayalı dururken pil gerilimine bakılır. Kayıtlarda şarj başlayınca ilk
// 2-5 s'de 0,09-0,16 V yükseldi, pin tutmayınca en çok 0,02 V oynadı.
const uint32_t Y_PIL_BAS_MS = 2000, Y_PIL_EN_AZ_MS = 3500, Y_PIL_SON_MS = 4500;
const float Y_PIL_DOLU = 12.2f;      // V: dolu pil az yükselir, bunun üstünde bakılmaz
const uint8_t Y_PIL_DENEME = 5;      // bu kadar denemede yükselmediyse istasyon beslemesizdir, robot dayalı kalır
const float Y_PIL_KAY[] = {-0.010f, 0.020f, -0.030f, 0.040f, -0.020f};   // m: yan alıcılar eşitken denenecek kaymalar (+ sola)
float yPilRef = 0, yPilTop = 0, yPilYol = 0;   // yPilYol: yaklaşırken pilin yavaş ortalaması
uint16_t yPilN = 0;
const uint32_t Y_SUS_MS = 90000;     // istasyon susarsa dayalı beklenecek en uzun süre
bool yPilSus = false;
uint32_t yPilBas = 0;                // 0: robot daha durulmadı
uint8_t yPilDeneme = 0;
uint32_t yDegMs = 0;          // istasyona değdiği an
bool yMiknatis = false;       // geri çekilmek istedi ama mıknatıs bırakmadı: pin tutuyor, bir daha asılma
float yGeriYol0 = 0;
// Mıknatıs pini kenarından yakalayınca robot duruyor ama uçlar üst üste gelmediği için şarj başlamıyor. Kopmadan yerinde
// birkaç derece sağa sola dönünce pin yerine kayar.
uint32_t yOynatMs = 0;        // 0: oynatma yok
uint8_t yOynatSay = 0;
const uint32_t Y_OYNAT_MS = 4000, Y_OYNAT_YARIM = 1000;
const float Y_OYNAT_DON = 9.0f;        // derece/s
const uint8_t Y_OYNAT_ENCOK = 0;     // 04:45: robot oturmuş ve ışık yanmışken oynatmak şarjı kopardı, artık oynatma yok
const uint32_t Y_PIL_MIK_MS = 25000;   // mıknatıs tutarken şarjın başlaması beklenen en uzun süre
// İnce arama: iki yan alıcı da görürken pin tutmadıysa robot en çok 1-2 cm yandadır, IR bundan iyisini ölçemez. O yerin
// çevresi 6 mm'lik adımlarla denenir. Konum enkoderden tutulur (gelişler arası fark 2-3 mm), IR düzeltmesi yapılmaz.
// Yandan gelince robot istasyonun hangi yöne baktığını bilemez (tek verici). Ortada tutmazsa istasyonun yeri aynı
// kalır, geliş yönü 20 ve 40 derece sağa sola çevrilerek denenir.
struct YAra { float yan, aci; };       // m (+ sola), derece
const YAra Y_ARA_YER[] = {{-0.006f, 0}, {0.006f, 0}, {0, 20}, {-0.006f, 20}, {0.006f, 20},
                          {0, 40}, {-0.006f, 40}, {0.006f, 40},
                          {0, -20}, {-0.006f, -20}, {0.006f, -20}, {0, -40}};
const uint8_t Y_ARA_ADET = 12, Y_ARA_20 = 3, Y_ARA_40 = 6;   // 20 ve 40 derecenin ilk sırası
float yAraKay = 0, yAraKaySon = 0;     // m, + sola: bu açıda yan alıcıların gösterdiği kayma
uint8_t yAraKayNo = 0;
bool yAraOrta = false;                 // bu deneme kaymanın tam ortasına
const float Y_KOSE_ON = 0.0325f, Y_KOSE_YAN = 0.135f;   // m: tekerin ön dış köşesi, robotun ortasından
float yAraX = 0, yAraY = 0, yAraNor = 0;   // pinin yeri ve aramanın başındaki geliş yönü
bool yArama = false;
int8_t yAraIsaret = 1;
uint8_t yDusSay = 0;      // art arda dayanamadan geri gelme
float yDegYon = 0;        // değdiği andaki yön
uint8_t yAraNo = 0;
float yBasX = 0, yBasY = 0;   // yönün ilk ölçüldüğü yer (enkoder konumu)
bool yBasVar = false;
float yBasEgim = 0;        // derece: istasyona bastırma eğimi, robot durdukça yavaşça artar
const float Y_BIRAK_DON = 20.0f; // derece/s: gövde bundan hızlı dönerken motor kesilmez
const float Y_BIRAK_HIZ = 0.5f;  // tur/s: robot bundan hızlı geri sekerken motor kesilmez
const float Y_BAS_HIZ = 0.08f;   // tur/s: bastırırken hedef hız, robot bundan hızlı gidemez
bool yParGerek = false;    // pin ilk değişte tutmadı: sonraki değişte yüze dik yönü ölç
bool yDayandiMi = false;   // yaslanınca gövdenin gerçekten durduğu görüldü
float yParA = 0;
uint8_t yOturDeneme = 0, yDesenNo = 0, yKonAdim = 0;
const uint32_t Y_YASLAN_MAX_MS = 8000;
const float Y_YASLAN_YOL = 0.04f;    // m: eğilirken bundan fazla giderse önünde istasyon yok
const uint8_t Y_YASLAN_DENEME = 4;
uint8_t yYasDeneme = 0;
uint32_t yDurduMs = 0;
float yYasYol = 0, yYasSonYol = 0;
const uint32_t Y_KALK_MS = 1000;     // istasyondan kalkarken doğrulma süresi
float yYasBas = 0;                   // yaslanma ya da kalkma başındaki eğim, derece
uint32_t yKalkMs = 0;                // 0 değilse robot istasyondan kalkıyor
uint32_t yKopmaMs = 0, yCikMs = 0;
bool ySarjOlculur = true;            // istasyondayken kontağın kopması ölçülebiliyor mu
// Kendiliğinden başlama
const uint8_t Y_OTO_HAK = 3;         // bir görevde en fazla kendiliğinden deneme
const uint16_t Y_OTO_PAKET = 4;      // 2 s'de en iyi alıcıda en az bu kadar paket
uint8_t yOtoHak = Y_OTO_HAK;

// VP bölücüsü takılı değilse pin boşta kalır ve rastgele gerilim gösterebilir. Robot istasyona doğru ilerlemeye
// başlamadan şarj gerilimi görünüyorsa bu ölçüme o yanaşmada güvenilmez, robot istasyona dayanınca durur.
bool yKontakGuvenilir = true, yYaklasti = false;
uint16_t yBozuk = 0;                           // son ekran satırından beri çözülemeyen IR çerçevesi (parazit belirtisi)
bool yOlculur() { return SARJ_ALGILAMA_BAGLI && yKontakGuvenilir; }
bool yKontakta() { return yKontakGuvenilir && sarjda(); }

bool yanasmaAktif() { return yDurum != Y_YOK; }
uint8_t yanasmaDurumNo() { return yDurum; }

// Kendiliğinden biten işler (kalibrasyon): dur, dengede kal
void yBitir() {
  yDurum = Y_YOK;
  yKalibre = false;
  hedefHiz = 0;
  hedefDonus = 0;
  irKapat();
}

// Robotun yönü, derece (+ sola), enkoderden
float yRobotYonu() { return (konumSag() - konumSol()) * PI * A.teker_cap / A.iz * 180.0f / PI; }
// Bir yana paket geldi
float yYol();
float yYuzeUzaklik();
// Uzakta hızlı, istasyona yaklaştıkça yavaş. kalan: istasyona ya da yavaşlanacak yere kalan yol, m
#ifndef Y_HIZ_UZAK
#define Y_HIZ_UZAK 0.32f     // tur/s
#endif
#ifndef Y_HIZ_YAKIN
#define Y_HIZ_YAKIN 1.0f     // yn_hiz'in katı
#endif
float yHizSec(float kalan) {
  float yakin = A.yn_hiz * Y_HIZ_YAKIN;
  return constrain(yakin + (kalan - 0.06f) * 5.0f, yakin, fmaxf(Y_HIZ_UZAK, yakin));
}
void yPaket(uint8_t yan, uint32_t t, float yon) {
  if (yan < 2) yPktYol[yan] = yYol();
  for (uint8_t i = Y_AC - 1; i > 0; i--) {
    yanMs[yan][i] = yanMs[yan][i - 1];
    yanPaketYon[yan][i] = yanPaketYon[yan][i - 1];
  }
  yanMs[yan][0] = t;
  yanPaketYon[yan][0] = yon;
}
// Son Y_GORUR_MS içinde en az n paket geldi mi (n: 1..Y_AC)
bool yPaketVar(uint8_t yan, uint8_t n, uint32_t t) { return yanMs[yan][n - 1] && t - yanMs[yan][n - 1] < Y_GORUR_MS; }

uint8_t yDilim(float yon) {
  float d = fmodf(yon, 360.0f);
  if (d < 0) d += 360.0f;
  return (uint8_t)(d / 10.0f) % Y_DILIM;
}
void yHaritaSil() {
  for (uint8_t i = 0; i < Y_DILIM; i++) yHarSure[i] = yHarPaket[0][i] = yHarPaket[1][i] = 0;
}
// i. dilim çevresinde (30 derece) bir yanın paket hızı, paket/s
float yHarHiz(uint8_t yan, int i) {
  float p = 0, sn = 0;
  for (int k = -1; k <= 1; k++) {
    int j = (i + k + Y_DILIM) % Y_DILIM;
    p += yHarPaket[yan][j];
    sn += yHarSure[j];
  }
  return sn > 0.2f ? p / sn : 0;
}
// Bütün tura bakıp en çok paketin geldiği yönü bul. Belirgin bir yön yoksa false.
bool yEnGucluYon(float yon, float& sonuc) {
  int tepe = 0;
  float enCok = 0, toplam = 0;
  for (int i = 0; i < Y_DILIM; i++) {
    // Tek dilim yanıltabilir: 70 derecelik kesimin toplamına bak
    float h = 0;
    for (int k = -3; k <= 3; k++) h += yHarHiz(0, (i + k + Y_DILIM) % Y_DILIM) + yHarHiz(1, (i + k + Y_DILIM) % Y_DILIM);
    h /= 14.0f;
    toplam += h;
    if (h > enCok) { enCok = h; tepe = i; }
  }
  float ort = toplam / Y_DILIM;
  if (enCok < 0.4f || enCok < 1.6f * ort) return false;
  // Her yan için o kesimin ağırlık merkezi; ikisinin ortası istasyonun yönü
  float merkez = 0;
  for (uint8_t y = 0; y < 2; y++) {
    float a = 0, ab = 0;
    for (int k = -8; k <= 8; k++) {
      float w = yHarHiz(y, (tepe + k + Y_DILIM) % Y_DILIM) - 0.5f * enCok;
      if (w > 0) { a += w; ab += w * k; }
    }
    if (a <= 0) return false;
    merkez += 0.5f * ab / a;
  }
  float hedef = (tepe + 0.5f + merkez) * 10.0f;
  sonuc = yon + remainderf(hedef - yon, 360.0f);   // en kısa dönüş
  yAc = (uint8_t)constrain(lroundf(0.6f * enCok * Y_GORUR_MS / 1000.0f), (long)Y_AC_MIN, (long)Y_AC);
  return true;
}

// İstasyona doğru gidilen yol, m
float yYol() { return A.yn_yon * 0.5f * (konumSag() + konumSol()) * PI * A.teker_cap; }
// Derece/s -> tekerlek hız farkı (tur/s)
float yDereceden(float d) { return d * PI / 180.0f * A.iz / (PI * A.teker_cap); }
// Hedef yöne dön ve orada tut. Sonuç: hedefDonus (tur/s)
float yYonTut(float yon) {
  float k = 1.5f * A.yn_kp / 0.4f;   // yn_kp = 0.4 iken 1.5 (derece/s) / derece
  float lim = fabsf(A.yn_ara) * 1.5f;
  return constrain(yDereceden(k * (yHedef - yon)), -lim, lim);
}

// Eksen ayarı denge ayarlarından ayrı bir yerde ("yanasma") saklanır; 'kaydet' ve 'varsayilan' onu etkilemez.
void yEksenOku() {
  if (yEksenOkundu) return;
  yEksenOkundu = true;
  Preferences p;
  if (!p.begin("yanasma", true)) return;   // hiç kaydedilmemiş
  yEksen = constrain(p.getFloat("eksen", 0.0f), -Y_EKSEN_MAX, Y_EKSEN_MAX);
  p.end();
}

void yEksenYaz(float d) {
  yEksenOkundu = true;
  yEksen = constrain(d, -Y_EKSEN_MAX, Y_EKSEN_MAX);
  Preferences p;
  p.begin("yanasma", false);
  p.putFloat("eksen", yEksen);
  p.end();
}

void yanasmaDurumu(uint8_t yeni) {
  if (yeni != yDurum) Log.printf("Yanasma: %s -> %s\n", Y_AD[yDurum], Y_AD[yeni]);
  yDurum = yeni;
  yDurumMs = millis();
  yOturmaMs = 0;
}

void yanasmaIptal(const char* neden) {
  if (yDurum == Y_YOK) return;
  if (yDurum == Y_BIRAK && durum == DENGE) motorEtkin(true);
  Log.printf("Yanasma iptal: %s\n", neden);
  yBitir();
}

// Seri porttan gelen satırda "yanas"tan sonraki kelime. Komut satırı komutIsle() içinde strtok ile bölünmüş
// haldedir ("yanas\0kalib"). Telefondan başlatılınca satır boştur, NULL döner.
const char* yArguman(uint8_t n) {
  const char* son = satir + satirUz;
  const char* p = satir;
  while (p < son && *p == ' ') p++;
  if (strcmp(p, "yanas") != 0) return NULL;
  for (uint8_t i = 0; i < n; i++) {
    p += strlen(p) + 1;
    while (p < son && *p == ' ') p++;
    if (p >= son) return NULL;
  }
  return p;
}

void yAramaBasla(float yon) {
  yBasYon = yAraBas = yon;
  yHaritaSil();
  yKenarVar = false;
  yanasmaDurumu(Y_ARA);
}

void yanasmaBaslat() {
  yEksenOku();
  const char* a = yArguman(1);
  if (a && !strcmp(a, "eksen")) {
    const char* d = yArguman(2);
    if (d) yEksenYaz(atof(d));
    Log.printf("Eksen ayari: %+.1f derece (+ sola)\n", yEksen);
    return;
  }
  bool kalibre = a && !strcmp(a, "kalib");
  if (durum != DENGE) { Log.println(F("Once dengeyi baslat (BOOT ya da 'basla').")); return; }
  if (test != T_YOK) { Log.println(F("Once testi bitir (Enter).")); return; }
  if (yKalkMs) { Log.println(F("Robot istasyondan ayriliyor, bekle.")); return; }
  // hareketIptal() hız döngüsünün integralini sıfırlar. Robot yerinde dururken bu integral denge açısındaki
  // küçük hatayı karşılıyor; sıfırlanınca robot dönmeye başlamadan bir süre ileri ya da geri kayıyordu.
  bool duruyordu = hareket == H_YOK;
  float vi = vIntegral, ti = tIntegral;
  hareketIptal();
  if (duruyordu) { vIntegral = vi; tIntegral = ti; }
  irAc();
  uint16_t s, o, g, d, kod[IR_KOMUT_ADET];
  irSayilariAl(s, o, g, d);
  irKodSayilariAl(kod);
  ySol = yOrta = ySag = 0;
  yTopSol = yTopOrta = yTopSag = 0;
  yPaketSifirla();
  yV4Adim = yV4Sonda = 0;
  yV5Sifirla();
  yV7IlkTarama = true; yV7Tur = 0;
  yV7Kip = !kalibre && A.yn_v7 > 0.5f;
  yV4SondaBaz = yRobotYonu();
  for (uint8_t i = 0; i < 3; i++) {
    yanGorur[i] = false;
    for (uint8_t k = 0; k < Y_AC; k++) yanMs[i][k] = 0;
  }
  yAc = Y_AC;
  yHarMs = millis();
  yBaslangicMs = yPencereMs = yLogMs = millis();
  yKontakMs = 0;
  yBozuk = 0;
  yYaklasti = false;
  yYasDeneme = 0;
  yPx = yPy = 0;
  yYerVar = false;
  yPoSol = konumSol(); yPoSag = konumSag();
  yNorVar = yElVar = yDuz = yTuttu = yParGerek = false;
  yOturDeneme = yDesenNo = 0;
  yYanDeneme = yPilDeneme = 0;
  yArama = yMiknatis = false;
  yDusSay = 0;
  yOynatMs = 0; yOynatSay = 0;
  yBasVar = false;
  yKontakGuvenilir = !sarjda();
  if (!yKontakGuvenilir)
    Log.printf("UYARI: sarj girisi simdiden %.2f V. Robot istasyondaysa once 'cik'. Degilse VP bolucusunu kontrol et, "
               "bu yanasmada sarj olcumune bakilmayacak.\n", sarjVoltaji());
  yDuzeltme = yDeneme = 0;
  yYon = A.yn_ara >= 0 ? 1 : -1;
  yKalibre = kalibre;
  yKalYon = yHedef = yRobotYonu();
  yYolBas = yYol();
  yDurum = Y_YOK;
  if (kalibre) Log.println(F("Eksen kalibrasyonu: robot saga sola donup olcecek, dokunma."));
  else Log.printf("Yanasma basladi, yontem: %s. Iptal: 'yanas dur' ya da 'dur'.\n", yV7Kip ? "V7 (360 tarama)" : "kenar olcumu");
  if (!SARJ_ALGILAMA_BAGLI && !kalibre)
    Log.println(F("Not: sarj algilama (VP bolucusu) bagli degilse robot kontagi goremez, istasyona dayaninca durur."));
  yAramaBasla(yHedef);
}

void yanasmaCik() {
  if (durum == SARJDA) { sarjdanKalk(); return; }
  if (durum != DENGE) { Log.println(F("Once dengeyi baslat.")); return; }
  yanasmaIptal("cik komutu");
  yOtoHak = 0;   // ayrılınca kendiliğinden geri dönmesin
  Log.printf("Istasyondan %.2f m uzaklasiyor.\n", A.yn_cik_m);
  hareketBaslat(H_DUZ, -A.yn_yon * A.yn_cik_m);
}

void yYanOlc(float genis) { if (genis > 50.0f && genis < 100.0f) yKenarTan = constrain(tanf(0.5f * genis * PI / 180.0f) + 0.06f, 0.75f, 1.0f); }

// Robot istasyona değdiği anda verici robotun ne kadar yanında, m (+ solda)
float yYanKacik(uint32_t t) {
  float bas = fmaxf(yYol(), yEnIleri), d[2];
  bool kayip[2];
  for (uint8_t i = 0; i < 2; i++) {
    float geri = bas - yPktYol[i];
    kayip[i] = t - yanMs[i][0] > 600 && geri > 0.010f;
    d[i] = (kayip[i] ? geri : 0) + A.yn_ali;
  }
  if (!kayip[0] && !kayip[1]) return 0;
  float m;
  if (kayip[0] && kayip[1]) {
    m = 0.5f * yKenarTan * (d[1] - d[0]);
    // 3 cm'den çok yandaysa öbür alıcı kenardan değil dipte sustu: hesap tek yandan yapılır
    if (fabsf(m) > Y_ALICI_YAN) m = m > 0 ? yKenarTan * d[1] - Y_ALICI_YAN : -(yKenarTan * d[0] - Y_ALICI_YAN);
  }
  else if (kayip[1]) m = fmaxf(yKenarTan * d[1] - Y_ALICI_YAN, 0.0f);
  else m = -fmaxf(yKenarTan * d[0] - Y_ALICI_YAN, 0.0f);
  return constrain(m, -0.10f, 0.10f);
}

float yYanSon = 0;    // m: son yana düzeltme
bool yDegdi = true;   // yCx, yCy gerçekten değilen yer mi
// Geri çekil, m kadar yana kay ve aynı yönde dümdüz gel (yön yeniden ölçülmez)
void yYanGeri(float m, const char* neden) {
  if (yArama) {   // ince arama: yön sabit, hedef ızgaradaki yer
    const YAra& d = Y_ARA_YER[yAraNo ? yAraNo - 1 : 0];
    yElVar = false;
    yNor = yAraNor + yAraIsaret * d.aci; yNorVar = true;
    float nr = yNor * PI / 180.0f;
    // Robot a derece çapraz değdiyse önce köşesi değmiştir, pin görünenden daha ileridedir.
    float a0 = fabsf(d.aci) * PI / 180.0f, n0 = yAraNor * PI / 180.0f;
    float ek = d.aci != 0 ? fmaxf(Y_KOSE_ON + Y_KOSE_YAN * tanf(a0) - Y_ON, 0.0f) : 0;
    float ax = yAraX + ek * cosf(n0), ay = yAraY + ek * sinf(n0);
    yCx = ax - Y_ON * cosf(nr); yCy = ay - Y_ON * sinf(nr);   // bu yönden gelince robotun değeceği yer
    yGeriBasla(neden);
    if (yDurum != Y_GERI) return;
    yEl = -ax * sinf(nr) + ay * cosf(nr) + yAraKay + (yAraNo && !yAraOrta ? d.yan : 0);
    yElVar = true;
    yDesenNo = 0;
    return;
  }
  // İstasyonun yeri artık belli: robotun ön yüzü, m kadar yanda. Yönün ölçüldüğü yerden oraya giden doğru, istasyona
  // düz geliş yönüdür. Robot ilk gelişte çapraz geldiyse sonraki geliş bu yönde olur, yoksa pinler karşılaşmıyor.
  float h = yRobotYonu(), hr = h * PI / 180.0f, n = h;
  float sx = yPx + Y_ON * cosf(hr) - m * sinf(hr), sy = yPy + Y_ON * sinf(hr) + m * cosf(hr);
  if (yBasVar && hypotf(sx - yBasX, sy - yBasY) > 0.25f) {
    float f = remainderf(atan2f(sy - yBasY, sx - yBasX) * 180.0f / PI - h, 360.0f);
    if (fabsf(f) > 1.5f && fabsf(f) < 20.0f) {
      n = h + constrain(f, -12.0f, 12.0f);
      Log.printf("Gelis yonu %+.1f derece duzeltildi.\n", n - h);
    }
  }
  yNor = n; yNorVar = true; yElVar = false;
  yDegmeYeri();
  yGeriBasla(neden);
  if (yDurum != Y_GERI) return;
  float nr = yNor * PI / 180.0f;
  yEl = -sx * sinf(nr) + sy * cosf(nr);
  yElVar = true;
  yDesenNo = 0;
}

// İstasyona değince: robot yanda kaldıysa motorları kesme, geri çekil, yana kay ve düz gel. true: düzeltme başladı
// enAz: 0 değilse robot dururken bir yan alıcının sustuğu kesin; yön onun işareti, en az bu kadar kay
bool yYanDuzelt(uint32_t t, float enAz) {
  if (yArama) return false;
  float m = yYanKacik(t) - A.yn_yon * A.yn_kay;
  // Bir yan tamamen susmadan da zayıflar: son 2 s'de öbürünün yarısından az paket aldıysa robot biraz yandadır
  if (enAz == 0 && fabsf(m) < Y_YAN_TAMAM && yPaketDolu >= Y_PAKET_PENCERE) {
    int p0 = yPaketToplam[A.yn_ters >= 0 ? 0 : 2], p1 = yPaketToplam[A.yn_ters >= 0 ? 2 : 0];
    if (p0 >= 5 && 2 * p1 <= p0) m = Y_YAN_AZ;
    else if (p1 >= 5 && 2 * p0 <= p1) m = -Y_YAN_AZ;
    if (yYanDeneme > 0 && m * yYanSon > 0) m *= 1.5f;   // aynı yana ikinci kez: az gelmiş
  }
  if (enAz > 0) m = constrain(m, enAz, 0.025f);
  else if (enAz < 0) m = constrain(m, -0.025f, enAz);
  Log.printf("Yana kaciklik: %+.1f cm (+ istasyon solda), %u. degme\n", 100.0f * m, yYanDeneme + 1);
  // Ölçüm 1-2 cm oynar. Yön değiştiren düzeltme yarım uygulanır, yoksa robot sağa sola gidip geliyordu.
  if (yYanDeneme == 0) yYanSon = 0;
  if (yYanSon * m < 0) m = constrain(m, -0.5f * fabsf(yYanSon), 0.5f * fabsf(yYanSon));
  float tamam = enAz != 0 ? 0.004f : yYanDeneme >= 2 ? 0.012f : Y_YAN_TAMAM;
  if (fabsf(m) < tamam || yYanDeneme >= Y_YAN_MAX) return false;
  yYanSon = m;
  yYanDeneme++;
  yDegdi = true;
  yYanGeri(m, "yana kaymis, duzeltip yeniden gelecek");
  return true;
}

// Giderken: bir yan alıcı uzun süredir susuyor, öbürü görüyorsa robot istasyonun yanına gidiyordur. Değmeyi bekleme.
bool yYanKontrol(uint32_t t) {
  if (yArama) return false;
  if (yYanDeneme >= Y_YAN_MAX) return false;
  // Ölçüm zayıfken (uzaktan) yan alıcı baştan susuk olabilir: ancak bu gidişte görüp sonra sustuysa say
  if (yGenis < 24.0f && !yDuz && (yPktYol[0] < yYakYol + 0.02f || yPktYol[1] < yYakYol + 0.02f)) return false;
  float yol = yYol(), g0 = yol - yPktYol[0], g1 = yol - yPktYol[1];
  bool k0 = t - yanMs[0][0] > 700 && g0 > Y_YAN_YOL, k1 = t - yanMs[1][0] > 700 && g1 > Y_YAN_YOL;
  if (k0 == k1 || t - yanMs[k0 ? 1 : 0][0] > 500) return false;
  float m = constrain(yKenarTan * ((k0 ? g0 : g1) + 0.05f) - Y_ALICI_YAN, 0.02f, 0.08f);
  if (k0) m = -m;
  yYanDeneme++;
  yYanSon = m;
  yDegdi = false;
  Log.printf("Giderken bir yan alici sustu: istasyon yaklasik %+.0f cm yanda (+ solda).\n", 100.0f * m);
  yYanGeri(m, "istasyonun yanina gidiyor, kayip yeniden gelecek");
  return true;
}

// Ölçülen ortaya göre hedefi belirle (kalibrasyonda: farkı kaydet ve başlangıç yönüne dön)
void yOlcumBitti(float birakma) {
  float orta = 0.5f * (yKenar + birakma);
  yYanOlc(yYon * (birakma - yKenar));
  yGenis = yYon * (birakma - yKenar);   // iki yanın birlikte gördüğü açı; eksi ise ikisinin de görmediği boşluk
  if (yKalibre) {
    float fark = yKalYon - orta;
    if (fabsf(fark) > Y_EKSEN_MAX) {
      yanasmaIptal("kalibrasyon olmadi, fark 45 dereceden buyuk. Robotu tam istasyona cevir");
      return;
    }
    yEksenYaz(fark);
    yHedef = yKalYon;
  } else {
    // Pin yana kaçıksa verici yerine onun yanına nişan al (istasyon ölçüm yerinden yaklaşık 30 cm önde)
    yHedef = orta + yEksen;
    yNisan = yHedef - atan2f(A.yn_kay, 0.30f) * 180.0f / PI;
  }
  Log.printf("Olcum: ortak gorus %.0f derece, orta %+.1f, eksen %+.1f, hedefe %+.1f derece\n", yGenis, orta, yEksen,
             yHedef - yRobotYonu());
  yDuzeltme = 0;
  if (!yBasVar) { yBasX = yPx; yBasY = yPy; yBasVar = true; }
  if (!yKalibre && yNorVar && yPinHesapla(yHedef)) { yKonumBasla(); return; }
  if (!yKalibre) yHedef = yNisan;
  yanasmaDurumu(Y_DON);
}

// Son ölçümden beri beklenen yolun dörtte biri bile gidilmediyse robot istasyona dayanmıştır
bool yDayandi(uint32_t t) {
  float beklenen = A.yn_hiz * PI * A.teker_cap * (t - yDayanMs) / 1000.0f;
  if (yYol() - yDayanYol >= 0.25f * beklenen) return false;
  // Kontak görünmese de dayandığımızı biliyoruz: yaslanıp motorları kes
  if (A.yn_kapat > 0.5f && !yKalibre) {
    if (!yYanDuzelt(t, 0)) yaslanBasla();
    return true;
  }
  yanasmaIptal(yKontakGuvenilir ? "istasyona dayandi, ilerleyemiyor. Sarj gerilimi yok, kontaklari kontrol et"
                                : "istasyona dayandi, durdu. Sarj olculemiyor, isiktan kontrol et");
  hareketIptal();   // itmeye devam etmesin, olduğu yerde dengede kalsın
  return true;
}

void yYaklasBasla() {
  // Dönüşten önceki örnekler yeni yönde düzeltme yaptırmasın.
  yPaketSifirla();
  yTopSol = yTopOrta = yTopSag = 0;
  yPencereMs = millis();
  yDayanMs = millis();
  yDayanYol = yYol();
  yHizOrt = 0;
  ySeyir = false;
  yCarpMs = 0;
  yDuzMs = millis();
  ySapMs = 0;
  yDegSay = 0;
  yYakHedef = yHedef;
  yYakYol = yYol();
  yPktYol[0] = yPktYol[1] = yYakYol;
  yOrtala = 0;
  yEnIleri = yYol();
  yDarbeMs = 0;
  yIleriYol = yYol();
  yIleriMs = millis() + 1500;   // kalkışta geri kayabilir
  yanasmaDurumu(Y_YAKLAS);
}

// Değdiği anı yakala (0.1 s): teker takılıp yavaşlar, gövde ise ataletle öne yatmaya devam eder.
// Çarpma anı: gövde bir anda sarsılır. Mıknatıs pini yakaladığında motorlar açık kalırsa robot çekilmeyi denge kaybı
// sanıp kendini geri atıyor, pini koparıyordu. O yüzden sarsıntının ilk anında motorlar kesilir.
bool yCarpmaAni() {
  float v = A.yn_yon * 0.5f * (vSol + vSag), egim = A.yn_yon * (aci - A.ofset);
  if (!ySeyir || v < -0.1f || v > Y_SERT_HIZ || egim < -0.6f || egim > 3.0f) return false;
  if (fabsf(aciHizi) < Y_CARPMA_DON) return false;
  // Yeri önceden biliniyorsa yalnız orada say
  return !yDuz || !yDegdi || fabsf(yYuzeUzaklik()) < 0.03f;
}
bool yYeniDegdi() {
  float v = A.yn_yon * 0.5f * (vSol + vSag), egim = A.yn_yon * (aci - A.ofset), hedef = A.yn_yon * hedefAci;
  bool d = ySeyir && v < 0.35f * A.yn_hiz && egim > 0.3f && egim > hedef + 0.5f && A.yn_yon * aciHizi > -4.0f;
  yDegSay = d ? yDegSay + 1 : 0;
  return yDegSay >= 4;
}

// 50 Hz, yanaşma boyunca: tekerler kontrolden çıktıysa motorları bırak
uint32_t yKacmaMs = 0;   // bu ana kadar denetleme
bool yKacma(uint32_t t) {
  static uint8_t say = 0;
  // Geri çekilirken ve yana geçerken hızlanması normaldir, orada bırakılırsa robot boşta düşer
  if ((int32_t)(t - yKacmaMs) < 0 || yDurum < Y_YAKLAS || yDurum == Y_GERI || yDurum == Y_KONUM || yDurum == Y_CIKIS) { say = 0; return false; }
  bool k = fabsf(0.5f * (vSol + vSag)) > Y_KACMA_HIZ || fabsf(u) > Y_KACMA_GUC;
  say = k ? say + 1 : 0;
  if (say < 5) return false;   // 0.1 s
  say = 0;
  return true;
}

void yBirak() {
  if (yDurum != Y_YASLAN) yDegMs = millis();
  motorEtkin(false);
  yPilRef = yPilTop = yPilN = yPilBas = 0;
  yPilSus = false;
  hedefHiz = hedefDonus = 0;
  yDegmeYeri();
  yYasYol = yYol();
  Log.printf("Istasyona degdi, motorlar birakildi (egim %+.1f).\n", A.yn_yon * (aci - A.ofset));
  yanasmaDurumu(Y_BIRAK);
}

// Aynı yerde tutmadı: çevreyi ve öbür geliş yönlerini sırayla dene. acidan: robot çapraz değiyor, doğrudan açılara geç.
// yan: bir yan alıcı susmuşsa istasyonun olduğu yan (m, + sola), yoksa 0.
void yAraIleri(const char* neden, bool acidan, float yan) {
  yDusSay = 0;
  float donme = yRobotYonu() - yDegYon;
  if (yArama && yan != 0 && yAraKayNo < 3) {   // yön doğru olabilir ama pinin yanında: o yana kay, aynı yönde yeniden dene
    float k = yan > 0 ? 0.010f : -0.010f;
    if (yAraKaySon * k < 0) k = -0.5f * yAraKaySon;
    yAraKay += k; yAraKaySon = k; yAraKayNo++;
    yAraOrta = true;
    Log.printf("Istasyon %s, %.0f mm kayip ayni yonde yeniden.\n", yan > 0 ? "solda" : "sagda", 1000.0f * fabsf(k));
    yYanGeri(0, neden);
    return;
  }
  yAraOrta = false;
  if (!yArama) {
    // Çapraz değen robot yaslanınca istasyon yüzüne doğru biraz döner; döndüğü yan, dik yönün olduğu yandır.
    float don = donme;
    yAraKay = yAraKaySon = 0; yAraKayNo = 0;
    yAraIsaret = don < -0.7f ? -1 : 1;
    acidan = acidan && fabsf(don) > 1.5f;   // dönmediyse zaten dik duruyordur, açı deneme
    yAraNo = acidan ? Y_ARA_20 : 1;
    yDegmeYeri();
    float hr = yRobotYonu() * PI / 180.0f;
    yAraX = yCx + Y_ON * cosf(hr); yAraY = yCy + Y_ON * sinf(hr);
    yYanGeri(Y_ARA_YER[yAraNo - 1].yan, neden);   // yönü de düzeltir, arama boyunca o yön temel alınır
    yAraNor = yNor;
    Log.printf("Ince arama basliyor (degince %+.1f derece dondu).\n", don);
    yArama = yDurum == Y_GERI;
    if (yArama && acidan) yYanGeri(0, neden);
    return;
  }
  float eski = Y_ARA_YER[yAraNo - 1].aci;
  if (yAraNo >= Y_ARA_20 && yAraNo < Y_ARA_40 && donme * yAraIsaret > 1.0f) yAraNo = Y_ARA_40;   // hâlâ aynı yana dönüyor: daha da çapraz
  else yAraNo++;
  if (yAraNo > Y_ARA_ADET || Y_ARA_YER[yAraNo - 1].aci != eski) { yAraKay = yAraKaySon = 0; yAraKayNo = 0; }
  if (yAraNo > Y_ARA_ADET) {   // çevrede yok: IR ile yeniden ortala
    yArama = false;
    yYanDeneme = 0;
  } else Log.printf("Ince arama %u: %+.0f mm, gelis yonu %+.0f derece (+ sola).\n", yAraNo, 1000.0f * Y_ARA_YER[yAraNo - 1].yan, yAraIsaret * Y_ARA_YER[yAraNo - 1].aci);
  yYanGeri(0, neden);
}

void yBirakAdimi(uint32_t t) {
  float egim = A.yn_yon * (aci - A.ofset);
  aIntegral = vIntegral = tIntegral = 0;
  hedefHiz = hedefDonus = rampHiz = rampDonus = 0;
  // Öne yatarken motorlar geri açılmaz: istasyona dayanan robotta bu, tekerleri kaydırıp robotu fırlatıyordu.
  if (egim > Y_BIRAK_ON) {
    motorDurdur();
    yBitir();
    durum = DEVRIK;
    Log.printf("! Istasyona degdi ama dayanacak yer yok (egim %.0f), motorlar kapali. Kaldirip BOOT'a bas.\n", egim);
    return;
  }
  // Dayanan robot 2 dereceyi geçmez. Hızla öne yatıyorsa önünde destek yoktur: devrilmeden dengeyi geri al.
  if (egim > 3.0f && egim < 9.0f && A.yn_yon * aciHizi > 8.0f) {
    motorEtkin(true);
    yKacmaMs = t + 1500;
    yDegdi = false;
    Log.println(F("Onunde destek yok, dengeyi geri aldi."));
    if (yArama || ++yDusSay >= 2) yAraIleri("bosluga yaslandi", true, 0);
    else yYanGeri(0, "bosluga yaslandi");
    return;
  }
  if (egim < Y_BIRAK_ARKA) {   // istasyondan geriye düşüyor: dengeyi geri al
    motorEtkin(true);
    yKacmaMs = t + 1500;   // toparlanırken hızlanması normaldir
    yDegdi = true;
    if (yArama || ++yDusSay >= 2) yAraIleri("istasyondan geriye dustu", true, 0);
    else yYanGeri(0, "istasyondan geriye dustu");   // yeri ve yönü biliyor, yeniden taramadan düz gelir
    return;
  }
  if (!yPilBas) { yPilTop += pilVoltaji(); yPilN++; }   // şarj başlamadan önceki ortalama
  bool durgun = fabsf(aciHizi) < 6.0f;
  if (!durgun) yDurumMs = t;
  if (t - yDurumMs < Y_BIRAK_MS) return;
  if (egim > 12.0f) {   // destek yerine başka bir yere yaslandı
    motorDurdur();
    yBitir();
    durum = DEVRIK;
    Log.printf("! Yanlis yere yaslandi (%.0f derece), motorlar kapali. Kaldirip BOOT'a bas.\n", egim);
    return;
  }
  // Robot yaslanıp durdu, IR şimdi en güvenilir halinde. Bir yan görüyor öbürü hiç görmüyorsa pinin yanında duruyor:
  // kalk, geri çekil, o yana kay.
  uint32_t s0 = t - yanMs[0][0], s1 = t - yanMs[1][0];
  float yan = s1 > 900 && s0 < 600 ? Y_YAN_DUR : s0 > 900 && s1 < 600 ? -Y_YAN_DUR : 0;
  float pil = pilVoltaji();
  if (!yPilBas) {
    yPilBas = t;
    yPilRef = yPilYol > 8.0f ? fminf(yPilTop / yPilN, yPilYol + 0.02f) : yPilTop / yPilN;
    yPilTop = yPilN = 0;
    Log.printf("Dayali duruyor, yan alicilar %lu ve %lu ms once gordu, pil %.2f V.\n", (unsigned long)s0, (unsigned long)s1, pil);
    if (yan != 0 && !yArama && yYanDeneme < 3 && !yMiknatis && !yKontakta() && pil - yPilRef < 0.08f && yYanDuzelt(t, yan)) {
      motorEtkin(true);
      yKacmaMs = t + 1500;
      return;
    }
  }
  // Üç alıcı da sustuysa robot kaymamıştır, istasyonun elektriği kesilmiştir. Kalkıp aramak boşuna: dayalı bekle.
  static uint32_t susMs = 0;
  uint32_t so = t - yanMs[Y_ORTA][0], enAz = min(s0, min(s1, so)), enCok = max(s0, max(s1, so));
  bool sustu = enAz > 1500 && enCok - enAz < 800;   // üçü aynı anda sustu (yana kayınca tek tek susarlar)
  if (sustu && t - yPilBas < Y_SUS_MS) {
    if (!susMs) {
      susMs = t;
      Log.println(F("Istasyon sustu (beslemesi kesilmis olabilir), dayali bekliyor."));
      // Tam değdiği anda susması pinlerin birleştiğini gösterir (şarj akımı istasyonu bir an çökertiyor).
      if (t - enCok + 2500 > yDegMs) { yMiknatis = true; Log.println(F("Pin degdi: robot buradan kimildamayacak.")); }
    }
    yPilSus = true;
    return;
  }
  susMs = 0;
  if (yPilSus) {   // istasyon geri geldi: ölçüme baştan başla
    yPilSus = false;
    yPilBas = t; yPilTop = yPilN = 0;
    return;
  }
  if (A.yn_pil > 0 && pil > 8.0f && pil < Y_PIL_DOLU && !yKontakta()) {
    uint32_t gecen = t - yPilBas;
    if (gecen < Y_PIL_BAS_MS) return;
    yPilTop += pil; yPilN++;
    float artis = yPilTop / yPilN - yPilRef;
    if (gecen < Y_PIL_EN_AZ_MS) return;
    if (artis >= A.yn_pil + (gecen < Y_PIL_SON_MS ? 0.015f : 0)) Log.printf("Pin tuttu: pil %+.2f V yukseldi, sarj basladi.\n", artis);
    else if (yMiknatis && gecen > 6000 && yOynatSay < Y_OYNAT_ENCOK) {
      Log.printf("Miknatis tutuyor ama sarj yok (pil %+.2f V): yeniden oynatiyor (%u).\n", artis, yOynatSay + 1);
      uint8_t n = yOynatSay + 1;
      motorEtkin(true);
      yKacmaMs = t + 1500;
      vIntegral = tIntegral = 0;
      yanasmaDurumu(Y_GERI);
      yGeriYol0 = yYol();
      yOynatMs = t; yOynatSay = n;
      return;
    }
    else if (gecen < (yMiknatis ? Y_PIL_MIK_MS : Y_PIL_SON_MS)) return;
    else if (yMiknatis) Log.println(F("Miknatis tutuyor ama pil yukselmedi: istasyonun beslemesine ve pinlere bak. Dayali kaliyor."));
    else if (yPilDeneme < Y_PIL_DENEME) {
      Log.printf("Sarj baslamadi (pil %+.2f V), kalkip yeniden deneyecek.\n", artis);
      float kay = yan != 0 ? yan : Y_PIL_KAY[yPilDeneme];
      if (yan != 0 && yYanSon * yan < 0) kay = (yan > 0 ? 1.0f : -1.0f) * fmaxf(0.5f * fabsf(yYanSon), 0.004f);
      motorEtkin(true);
      yKacmaMs = t + 1500;
      yDegdi = true;
      if (yArama || yan == 0 || yYanDeneme >= 3) { yAraIleri("pin tutmadi", yan != 0, yan); return; }
      yPilDeneme++;
      yYanSon = kay;
      yYanGeri(kay, "pin tutmadi");
      return;
    } else Log.println(F("Pil hic yukselmedi: istasyonun beslemesine ve pinlere bak. Robot dayali kaliyor."));
  }
  bool olculur = yOlculur() && yKontakta();
  if (A.yn_vp > 0.5f && !yKontakta()) {   // yaslandı ama pin tutmadı: kalk, ortala, yeniden dene
    motorEtkin(true);
    if (!yNorVar) { yNor = yRobotYonu(); yNorVar = true; }
    yGeriBasla("pin tutmadi (gerilim yok)");
    return;
  }
  motorDurdur();
  yBitir();
  durum = SARJDA;
  yKopmaMs = yCikMs = 0;
  ySarjOlculur = olculur;
  yPilMs = t;
  Log.printf("SARJDA: robot istasyona yaslandi (%.1f derece), motorlar kapali. Pil %.2f V.\n", egim, pilVoltaji());
}

// Yaklaşırken 50 Hz: robot yol alıyorken birden duruyorsa istasyona değmiştir. Beklemeden yaslanmaya geçilir,
// yoksa pinler tutmuşken itmeye devam eden motorlar gövdeyi geriye devirir.

// Durmak tek başına değmek değildir: teker yere takılınca da robot durur. Yolun ortasında motorlar kesilince öne düştü
// (30 Aralık 03:15). Değme için sarsıntı görülmüş ya da istasyonun yeri önceki değişten biliniyor olmalı.
bool yDegmeKaniti(uint32_t t) {
  if (yKontakta() || (yDarbeMs && t - yDarbeMs < 6000)) return true;
  return yDuz && yDegdi && fabsf(yYuzeUzaklik()) < 0.03f;
}
bool yCarpti(uint32_t t) {
  if (ySeyir && t - yDurumMs > 1000 && fabsf(aciHizi) > Y_DARBE_DON) yDarbeMs = t;
  if (yYol() > yIleriYol + 0.010f) { yIleriYol = yYol(); yIleriMs = t; }
  if (hedefHiz * A.yn_yon < 0.5f * A.yn_hiz) yIleriMs = t;   // yerinde dönerken sayma
  yEnIleri = fmaxf(yEnIleri, yYol());
  if ((int32_t)(t - yIleriMs) > 3500) { yIleriMs = t; return true; }   // ileri gitmeye çalışıyor ama ilerlemiyor: dayanmış
  yHizOrt += 0.06f * (A.yn_yon * 0.5f * (vSol + vSag) - yHizOrt);   // yaklaşık 0.3 s ortalama
  if (yHizOrt > 0.6f * A.yn_hiz) ySeyir = true;
  // Bir teker köşeye takıldıysa öbürü gitmeye devam eder ve robot yönünden sapar
  float sap = fabsf(yRobotYonu() - yHedef);
  if (!ySeyir || sap < 6.0f) ySapMs = 0;
  else if (ySapMs == 0) ySapMs = t;
  else if (t - ySapMs > 250) return true;
  if (!ySeyir || yHizOrt > 0.2f * A.yn_hiz) { yCarpMs = 0; return false; }
  if (yCarpMs == 0) yCarpMs = t;
  return t - yCarpMs >= (yDegmeKaniti(t) ? Y_CARPMA_MS : 2500);   // sarsıntı yoksa daha uzun bekle, belki yere takılmıştır
}

// Yeniden ölçüme dön; çok tekrarlandıysa bırak
void yYenidenOlc(float yon, const char* neden) {
  if (yDeneme >= Y_DENEME_MAX) { yanasmaIptal(neden); return; }
  Log.printf("Yeniden olculuyor: %s\n", neden);
  yDuzeltme = 0;
  yAramaBasla(yon);
}

// Tek yan görüyor: hedefi o tarafa 3 derece kaydır
void yDuzelt(int8_t taraf, float yon) {
  if (yYol() - yDuzeltYol > 0.05f) yDuzeltme = 0;   // arada ilerlediyse sayma
  yDuzeltYol = yYol();
  if (++yDuzeltme > Y_DUZELT_MAX) { yYenidenOlc(yon, "sol ve sag esitlenemedi"); return; }
  yHedef = yon + taraf * Y_DUZELT;
  yanasmaDurumu(Y_DON);
}

// V4: her alıcının son paketi yakın zamanda gelmiş ve 2s penceresi dolu olmalı.
bool yV4Gorur(uint8_t i, uint32_t t) {
  return yPaketDolu >= Y_PAKET_PENCERE && yPaketToplam[i] >= Y_V4_MIN &&
         yV4SonPaket[i] && t - yV4SonPaket[i] < Y_V4_TAZE_MS;
}

// Yaklaşma sürebilir mi: üç alıcı da hâlâ görüyor ve yanlar belirgin biçimde ayrılmadı
bool yV7Surer(uint32_t t) {
  for (uint8_t i = 0; i < 3; i++)
    if (yPaketToplam[i] < Y_V7_SUR_MIN || t - yV4SonPaket[i] > Y_V7_SUR_TAZE_MS) return false;
  return abs((int)yPaketToplam[0] - (int)yPaketToplam[2]) < Y_V7_SUR_FARK;
}

void yV4OrnekBasla() {
  yPaketSifirla();
  yTopSol = yTopOrta = yTopSag = 0;
  yPencereMs = millis();
  yanasmaDurumu(Y_ARA);
}

// V7 hizalanamadı: aynı yanaşmada kenar yöntemiyle baştan ara
void yKenaraGec(float yon, const char* neden) {
  Log.printf("V7 olmadi (%s), kenar yontemine geciliyor.\n", neden);
  yV7Kip = false;
  hedefHiz = hedefDonus = 0;
  yBaslangicMs = yHarMs = millis();
  yYolBas = yYol();
  yDuzeltme = yDeneme = 0;
  yAc = Y_AC;
  yYon = A.yn_ara >= 0 ? 1 : -1;
  for (uint8_t i = 0; i < 3; i++) {   // V7'den kalan ölçümler kenar yöntemini yanıltmasın
    yanGorur[i] = false;
    for (uint8_t k = 0; k < Y_AC; k++) yanMs[i][k] = 0;
  }
  yAramaBasla(yon);
}

void yV7TaramaBasla(float yon) {
  if (yV7Tur >= 1) { yKenaraGec(yon, "ilk turda hizalanamadi"); return; }
  yV7IlkTarama = false;
  ++yV7Tur;
  yV7BasYon = yon;
  yV7SonMs = millis();
  yV7DonYon = (A.yn_ara >= 0 ? 1 : -1) * (yV7Tur % 2 ? 1 : -1);
  for (uint8_t i = 0; i < Y_V7_DILIM; i++) {
    yV7Sure[i] = 0;
    for (uint8_t k = 0; k < 3; k++) yV7Paket[k][i] = 0;
  }
  yV4Adim = yV4Sonda = 0;
  yV5Sifirla();
  hedefHiz = hedefDonus = 0;
  Log.printf("V7 360 TARAMA %u BASLADI (ileri/geri hareket yok)\n", (unsigned)yV7Tur);
  yanasmaDurumu(Y_OLC);
}

void yV7HaritaEkle(float yon, uint32_t t, uint16_t sol, uint16_t orta, uint16_t sag) {
  uint8_t i = yDilim(yon);
  yV7Sure[i] += (t - yV7SonMs) / 1000.0f;
  yV7SonMs = t;
  yV7Paket[0][i] += sol; yV7Paket[1][i] += orta; yV7Paket[2][i] += sag;
}

// 10 derece dilim ve iki komşusundaki paket hızları. Tur hızı değişse de ölçüm
// süresine bölündüğü için yalnız uzun süre durulan bir açı en iyi sanılmaz.
bool yV7Dogrultu(float yon, float& hedef) {
  float puan[Y_V7_DILIM] = {};
  bool merkezVar = false, herhangiVar = false;
  float enIyi = -1.0e6f, enDusuk = 1.0e6f;
  int tepe = 0;
  uint8_t genisGorus=0;
  for (uint8_t i = 0; i < Y_V7_DILIM; i++) {
    float sayi[3] = {}, sn = 0;
    for (int d = -1; d <= 1; d++) {
      int j = (i+d+Y_V7_DILIM)%Y_V7_DILIM;
      sn += yV7Sure[j];
      for (uint8_t k=0;k<3;k++) sayi[k] += yV7Paket[k][j];
    }
    if (sn < 0.2f) continue;
    float sol=sayi[0]/sn, orta=sayi[1]/sn, sag=sayi[2]/sn;
    merkezVar |= orta > 0.1f;
    herhangiVar |= sol+orta+sag > 0.1f;
    float minH=fminf(sol,fminf(orta,sag)), maxH=fmaxf(sol,fmaxf(orta,sag));
    if (minH>0.9f && minH>=0.65f*maxH) ++genisGorus;
    // Ortaya yüksek ağırlık, iki yanın ortak görüşüne ek puan, dengesizliğe ceza.
    puan[i] = 2.0f*orta + 3.0f*fminf(sol,sag) + 0.25f*(sol+sag) - 0.65f*fabsf(sol-sag);
    if (puan[i] > enIyi) {enIyi=puan[i];tepe=i;}
    enDusuk=fminf(enDusuk,puan[i]);
  }
  if (!herhangiVar) return false;
  if (genisGorus>=34 || enIyi-enDusuk < 0.4f) {
    // Her yönde aynı algılama: açı bilgisi yok, tarama öncesi yönü koru.
    hedef=yon+remainderf(yV7BasYon-yon,360.0f);
    Log.println(F("V7 UYARI: harita yon ayirt etmiyor; baslangic yonu secildi"));
    return true;
  }
  if (!merkezVar) {
    // Merkez görülmediyse en güçlü yan yönünü kaba aday olarak seç; ilerleme yok.
    float best=-1;
    for (uint8_t i=0;i<Y_V7_DILIM;i++) {
      float sn=0, sayi=0;
      for (int d=-1;d<=1;d++) {int j=(i+d+Y_V7_DILIM)%Y_V7_DILIM;sn+=yV7Sure[j];sayi+=yV7Paket[0][j]+yV7Paket[2][j];}
      if (sn>0.2f && sayi/sn>best) {best=sayi/sn;tepe=i;}
    }
  }
  float toplam=0, agirlik=0;
  if (merkezVar) for (int d=-2;d<=2;d++) {
    int j=(tepe+d+Y_V7_DILIM)%Y_V7_DILIM;
    float w=fmaxf(0.0f,puan[j]-enIyi*0.75f);
    toplam+=w*d;agirlik+=w;
  }
  float tahmin=(tepe+0.5f+(agirlik>0?toplam/agirlik:0.0f))*10.0f;
  hedef=yon+remainderf(tahmin-yon,360.0f);
  Log.printf("V7 HARITA HEDEF: %+.1f derece, en iyi puan %.2f, orta %s\n", hedef,enIyi,merkezVar?"VAR":"YOK");
  return true;
}

void yV4HedefeDon(float hedef) {
  hedefHiz = 0;
  if (++yV4Adim > Y_V4_ADIM_MAX) {
    Log.println(F("V7 yeniden 360 tarama: ince hizalama tamamlanamadi"));
    yV7TaramaBasla(yRobotYonu());
    return;
  }
  yHedef = hedef;
  Log.printf("V7 YON DUZELT: hedef %+.1f derece\n", yHedef);
  yanasmaDurumu(Y_DON);
}

// Paket sayıları fiziksel SOL/ORTA/SAG sırasındadır. yn_ters yön işaretini düzeltir.
void yV4Hizala(float yon, uint32_t t) {
  bool sol = yV4Gorur(0, t), sag = yV4Gorur(2, t);
  int fark = (int)yPaketToplam[0] - (int)yPaketToplam[2];
  int8_t fiziksel = 0;
  if (sol != sag) fiziksel = sol ? 1 : -1;
  else if (abs(fark) >= Y_PAKET_FARK) fiziksel = fark > 0 ? 1 : -1;
  if (fiziksel != 0) {
    int8_t yonIsareti = A.yn_ters >= 0 ? fiziksel : -fiziksel;
    // Yerinde toplanmış gerçek yön ölçümü; orta alıcı görünürken iki zıt
    // yön bulunduğunda istasyonun ortak görüş aralığına doğru aralık yarılama.
    if (yV4Gorur(1, t)) {
      if (yonIsareti > 0) {
        if (yV6UstVar && yon >= yV6Ust) yV6UstVar = false; // çelişkili/yansıyan örnek
        if (!yV6AltVar || yon > yV6Alt || !yV6UstVar) yV6Alt = yon;
        yV6AltVar = true;
      } else {
        if (yV6AltVar && yon <= yV6Alt) yV6AltVar = false;
        if (!yV6UstVar || yon < yV6Ust || !yV6AltVar) yV6Ust = yon;
        yV6UstVar = true;
      }
      if (yV6AltVar && yV6UstVar) {
        const float genislik = yV6Ust - yV6Alt;
        if (genislik <= 1.6f) {
          Log.println(F("V7 dar aralikta ortak gorus yok; tekrar taraniyor"));
          yV7TaramaBasla(yon);
          return;
        }
        yV4Sonda = 0;
        const float hedef = 0.5f * (yV6Alt + yV6Ust);
        Log.printf("V7 ARALIK [%+.2f,%+.2f] -> ORTA HEDEF %+.2f derece\n", yV6Alt, yV6Ust, hedef);
        yV4HedefeDon(hedef);
        return;
      }
    }
    // Normalize fark: 8/6 gibi küçük fark küçük, 8/0 büyük dönüş.
    float solAdet = sol ? (float)yPaketToplam[0] : 0.0f;
    float sagAdet = sag ? (float)yPaketToplam[2] : 0.0f;
    if (!sol && !sag) { solAdet = yPaketToplam[0]; sagAdet = yPaketToplam[2]; }
    float payda = solAdet + sagAdet;
    float hata = payda > 0 ? fabsf(solAdet - sagAdet) / payda : 0.0f;
    // İşaret değişimi aşmayı gösterir: kazancı azalt, aynı yönde kalırsa yavaş toparla.
    if (yV5OncekiTaraf && yV5OncekiTaraf != yonIsareti)
      yV5Kazanc = fmaxf(0.45f, yV5Kazanc * 0.60f);
    else if (yV5OncekiTaraf == yonIsareti)
      yV5Kazanc = fminf(1.0f, yV5Kazanc * 1.15f);
    yV5OncekiTaraf = yonIsareti;
    float aciAdim = constrain((5.0f + 21.0f * hata) * yV5Kazanc, 4.0f, 26.0f);
    yV4Sonda = 0;
    yV4SondaBaz = yon;
    Log.printf("V7 S:%u O:%u G:%u -> %s %.1f derece, e=%.2f K=%.2f\n",
               (unsigned)yPaketToplam[0], (unsigned)yPaketToplam[1], (unsigned)yPaketToplam[2],
               yonIsareti > 0 ? "SOL" : "SAG", aciAdim, hata, yV5Kazanc);
    yV4HedefeDon(yon + yonIsareti * aciAdim);
  } else {
    if (yV6AltVar && yV6UstVar) {
      // Orta noktada taraf bilgisi yoksa aralığın iki çeyreğini sırayla dene.
      if (yV4Sonda >= 2 || yV6Ust - yV6Alt <= 1.6f) {
        Log.println(F("V7 aralikta ortak yon bulunamadi; tekrar taraniyor"));
        yV7TaramaBasla(yon);
        return;
      }
      float oran = yV4Sonda == 0 ? 0.25f : 0.75f;
      ++yV4Sonda;
      yV4HedefeDon(yV6Alt + oran * (yV6Ust - yV6Alt));
      return;
    }
    // Eşit yan sinyaller ve eksik orta: yön bilgisi yok; kontrollü sağ-sol sonda.
    // Sabit merkez çevresinde 12, -12, 24, -24 ... derece; arama sınırlı.
    if (yV4Sonda >= 10) {
      Log.println(F("V7 yerel aramada yon bulunamadi; yeniden 360 tarama"));
      yV7TaramaBasla(yon);
      return;
    }
    if (yV4Sonda == 0) yV4SondaBaz = yon;
    int8_t isaret = (yV4Sonda % 2 == 0) ? 1 : -1;
    float aci = 12.0f * (1 + yV4Sonda / 2);
    ++yV4Sonda;
    yV4HedefeDon(yV4SondaBaz + (A.yn_ara >= 0 ? 1.0f : -1.0f) * isaret * aci);
  }
}

void yV4AdimIsle(float yon, uint32_t t) {
  const bool sol = yV4Gorur(0, t), orta = yV4Gorur(1, t), sag = yV4Gorur(2, t);
  const int fark = (int)yPaketToplam[0] - (int)yPaketToplam[2];
  const bool hizali = sol && orta && sag && abs(fark) < Y_PAKET_FARK;
  // Default hedefHiz=0: yalnız YAKLAS ve üç doğrulanmış alıcı ileri/geri hız üretebilir.
  if (yDurum != Y_YERLESTI && yYol() - yYolBas > Y_YOL_MAX) {
    yanasmaIptal("en uzun yol gidildi, kontak yok");
    return;
  }
  switch (yDurum) {
    case Y_OLC: {
      // Tek turu enkoderle say; bu durumda ileri/geri hız asla verilmez.
      if (yV7DonYon * (yon-yV7BasYon) >= 360.0f) {
        float hedef;
        if (yV7Dogrultu(yon,hedef)) yV4HedefeDon(hedef);
        else {Log.println(F("V7 ilk turda istasyon yok; ters yone yeniden tarama"));yV7TaramaBasla(yon);}
        break;
      }
      hedefDonus = yV7DonYon * fminf(0.30f, 2.0f*fabsf(A.yn_ara));
      break;
    }
    case Y_ARA:
      if (yV7IlkTarama) { yV7TaramaBasla(yon); break; }
      // Sabitken tam pencere toplanır.
      if (yPaketDolu < Y_PAKET_PENCERE) return;
      if (hizali) {
        yHedef = yon;
        yDayanMs = t; yDayanYol = yYol();
        yV4Adim = yV4Sonda = 0;
        Log.printf("V7 3 ALICI HIZALI, TAHMINI DOGRULTU %+.2f derece -> DUZ YAKLAS\n", yon);
        yV5Sifirla();
        yanasmaDurumu(Y_YAKLAS);
      } else {
        yV4Hizala(yon, t);
      }
      break;
    case Y_DON:
      if (fabsf(yHedef - yon) > Y_V4_TOL) {
        if (t - yDurumMs > 35000) { yanasmaIptal("yon donusu tamamlanamadi"); break; }
        yOturmaMs = 0;
        hedefDonus = yYonTut(yon);
        // Küçük açıda motorun ölü bölgesinde kalmasın; sadece dönüş durumunda.
        float altHiz = fminf(yDereceden(3.0f), fabsf(A.yn_ara) * 1.5f);
        if (fabsf(hedefDonus) < altHiz) hedefDonus = (yHedef > yon ? 1.0f : -1.0f) * altHiz;
        break;
      }
      if (!yOturmaMs) yOturmaMs = t;
      if (t - yOturmaMs >= 400) yV4OrnekBasla();
      break;
    case Y_YAKLAS:
      if (!yV7Surer(t)) {
        Log.println(F("V7 DUR: 3 alici birlikte hizali degil"));
        // Hareket sırasında toplanan paketler farklı açılara ait olabilir.
        // Önce dur, sonra aynı noktada yeniden ölç; yeni aralığı buradan kur.
        yV5Sifirla();
        yV4OrnekBasla();
        break;
      }
      hedefDonus = yYonTut(yon);
      hedefHiz = A.yn_yon * A.yn_hiz;
      if (t - yDayanMs > Y_DAYANMA_MS) {
        if (yDayandi(t)) break;
        yDayanMs = t; yDayanYol = yYol();
      }
      break;
    case Y_YERLESTI:
      // Kontak koparsa otomatik ileri hareket YOK; yeniden 3 alıcı doğrulanır.
      if (!yKontakta() && t - yDurumMs > 1000) {
        yYolBas = yYol(); yBaslangicMs = t;
        yV4Adim = yV4Sonda = 0;
        yV5Sifirla();
        yV4OrnekBasla();
      }
      break;
    default:
      yV4OrnekBasla();
      break;
  }
}

// disDongu() içinden 50 Hz çağrılır. Aktifse hedefHiz ve hedefDonus'u belirler.
void yanasmaAdimi() {
  if (yDurum == Y_YOK) return;
  if (durum != DENGE) { yanasmaIptal("robot dengede degil"); return; }
  uint32_t t = millis();
  yKonumGuncelle();
  if (t - yBaslangicMs > (uint32_t)(A.yn_sure * 1000.0f) && yDurum != Y_YERLESTI && yDurum != Y_YASLAN && yDurum != Y_CEK &&
      yDurum != Y_BIRAK) {
    yanasmaIptal("sure doldu");
    return;
  }

  // Gelen paketler: hangi alıcı, hangi yönde gördü
  float yon = yRobotYonu();
  uint16_t s, o, g, d;
  irSayilariAl(s, o, g, d);
  yBozuk += d;
  if (yV7Kip && yDurum == Y_OLC) yV7HaritaEkle(yon, t, s, o, g);
  uint8_t solYan = A.yn_ters >= 0 ? 0 : 1;   // sol alıcının gösterdiği yan
  if (s) { yPaket(solYan, t, yon); yV4SonPaket[0] = t; }
  if (g) { yPaket(1 - solYan, t, yon); yV4SonPaket[2] = t; }
  if (o) { yPaket(Y_ORTA, t, yon); yV4SonPaket[1] = t; }
  if (yDurum == Y_ARA || yDurum == Y_OLC) {
    uint8_t i = yDilim(yon);
    yHarSure[i] += (t - yHarMs) / 1000.0f;
    yHarPaket[solYan][i] += s;
    yHarPaket[1 - solYan][i] += g;
  }
  yHarMs = t;
  yTopSol += s; yTopOrta += o; yTopSag += g;
  if (t - yPencereMs >= 250) {
    float sn = (t - yPencereMs) / 1000.0f;
    yPencereMs = t;
    ySol += 0.5f * (yTopSol / sn - ySol);
    yOrta += 0.5f * (yTopOrta / sn - yOrta);
    ySag += 0.5f * (yTopSag / sn - ySag);
    yPaketPencereEkle(yTopSol, yTopOrta, yTopSag);
    yTopSol = yTopOrta = yTopSag = 0;
    uint16_t kod[IR_KOMUT_ADET];
    irKodSayilariAl(kod);
  }
  uint8_t kapa = yAc > 3 ? yAc - Y_KAPA_FARK : 1;
  for (uint8_t i = 0; i < 3; i++) {
    if (!yanGorur[i] && yPaketVar(i, yAc, t)) {
      yanGorur[i] = true;
      yanIlkYon[i] = yanPaketYon[i][yAc - 1];
    } else if (yanGorur[i] && !yPaketVar(i, kapa, t)) {
      yanGorur[i] = false;
    }
    // Bırakma kenarı: sinyalin hâlâ güçlü olduğu son yön (sonradan gelen tek tük yansıma kenarı kaydırmasın)
    if (yanGorur[i] && yPaketVar(i, yAc - 1, t)) yanSonYon[i] = yanPaketYon[i][0];
  }
  bool ikisi = yanGorur[0] && yanGorur[1];
  int8_t taraf = yanGorur[0] == yanGorur[1] ? 0 : (yanGorur[0] ? 1 : -1);   // yalnız bir yan görüyorsa dönülecek yön (+ sola)
  if (yanGorur[0] || yanGorur[1] || yanGorur[Y_ORTA] || yDurum == Y_ARA) ySinyalMs = t;
  uint32_t sessiz = t - ySinyalMs;   // hiçbir alıcı bu kadar süredir görmüyor

  if (t - yLogMs >= 1000) {
    yLogMs = t;
    Log.printf("IR 2s paket: S:%u O:%u G:%u pencere:%u/8\n", (unsigned)yPaketToplam[0], (unsigned)yPaketToplam[1], (unsigned)yPaketToplam[2], (unsigned)yPaketDolu);
    Log.printf("yanas %s  sol %.1f orta %.1f sag %.1f paket/s  yon %+.0f hedef %+.0f  yol %.2f m  bozuk %u  sarj %s\n",
               Y_AD[yDurum], ySol, yOrta, ySag, yon, yHedef, yYol() - yYolBas, yBozuk,
               !yKontakGuvenilir ? "olculemiyor" : sarjda() ? "evet" : "hayir");
    yBozuk = 0;
  }

  // Kontağa değdi mi (kalibrasyon dışında her adımda bakılır)
  if (yDurum == Y_YAKLAS) yYaklasti = true;
  if (yDurum == Y_YAKLAS || yDurum == Y_KONUM) {
    float p = pilVoltaji();
    yPilYol += (fabsf(p - yPilYol) > 1.0f ? 1.0f : 0.01f) * (p - yPilYol);   // 50 Hz, yaklaşık 2 s
  }
  if (yKontakGuvenilir && !yYaklasti && sarjda()) {
    yKontakGuvenilir = false;
    Log.println(F("UYARI: robot ilerlemeden sarj gerilimi gorundu. VP bolucusunu kontrol et, olcume bakilmayacak."));
  }
  if (yKontakta()) {
    if (yKontakMs == 0) yKontakMs = t;
  } else {
    yKontakMs = 0;
  }
  if (!yKalibre && yDurum != Y_YERLESTI && yDurum < Y_YASLAN && yKontakMs && t - yKontakMs > 200) {
    yanasmaDurumu(Y_YERLESTI);
    Log.println(F("Istasyona yerlesti, sarj kontaklarinda gerilim var."));
  }

  float yavas = fabsf(A.yn_ara);
  hedefHiz = 0;
  hedefDonus = 0;

  // İstasyona değdi: hemen yaslan (kontağın kesintisiz sürmesini bekleme)
  if (A.yn_kapat > 0.5f && !yKalibre && yYaklasti && yKontakGuvenilir && yDurum <= Y_YASLAN && sarjVoltaji() > Y_DEGME_V) {
    if (A.yn_vp > 0.5f) yBirak();   // pin değdi: motorları hemen bırak
    else if (yDurum != Y_YASLAN) yaslanBasla();
  }
  if (A.yn_kapat > 0.5f && !yKalibre && yDurum != Y_BIRAK && yKacma(t)) {
    float vi = A.yn_yon * 0.5f * (vSol + vSag);
    if (yYaklasti && vi < 0 && fabsf(aci - A.ofset) < 10.0f) {
      // İstasyondan geri sekti. Motor kesilirse önünde destek olmadığı için düşer: dengede kal, geri çekilip yeniden gel.
      Log.printf("Istasyondan geri sekti (%.1f tur/s), dengede kaliyor.\n", vi);
      yKacmaMs = t + 1500;
      yDegdi = true;
      yYanGeri(0, "geri sekti");
      sonKomutMs = t;
      return;
    }
    Log.printf("Tekerler hizlandi (%.1f tur/s, guc %.2f), motorlar birakiliyor.\n", 0.5f * (vSol + vSag), u);
    yBirak();
  }
  if (yDurum >= Y_YASLAN) {
    if (yDurum == Y_YASLAN) yaslanAdimi(t);
    else if (yDurum == Y_CEK) yCekAdimi(t);
    else if (yDurum == Y_GERI) yGeriAdimi(t, yon);
    else if (yDurum == Y_BIRAK) yBirakAdimi(t);
    else if (yDurum == Y_CIKIS) yCikisAdimi(t);
    else yKonumAdimi(t, yon);
    sonKomutMs = t;
    return;
  }

  if (yV7Kip) {
    if (yDurum != Y_YAKLAS && yDurum != Y_YERLESTI && t - yBaslangicMs > Y_V7_SURE_MS) yKenaraGec(yon, "60 s doldu");
    else yV4AdimIsle(yon, t);
    sonKomutMs = t;
    return;
  }

  // Tararken yerinde dur: robot 5-11 cm kayıyordu, yakın mesafede bu, ölçülen yönü 10 dereceden çok bozuyor.
  if (yDurum == Y_ARA || yDurum == Y_OLC || yDurum == Y_DON) {
    static float donYon = 0;
    static uint32_t donMs = 0;
    static bool geride = false;
    if (!yYerVar) { yYerVar = true; yYerX = yPx; yYerY = yPy; donYon = yon; donMs = t; geride = false; }
    float y = yon * PI / 180.0f;
    float e = (yYerX - yPx) * cosf(y) + (yYerY - yPy) * sinf(y);   // m, + istasyona doğru
    hedefHiz = A.yn_yon * constrain(e * Y_YER_KP / (PI * A.teker_cap), -0.25f, 0.25f);
    // İstasyona çok yakın başladıysa köşesi takılır, dönemez: önce biraz geri çekil, sonra taramaya baştan başla.
    if (geride) {
      if (fabsf(e) > 0.02f && t - donMs < 6000) { sonKomutMs = t; return; }
      geride = false;
      donYon = yon; donMs = t;
      yAramaBasla(yon);
    }
    if (yDurum == Y_DON || fabsf(yon - donYon) > 3.0f) { donYon = yon; donMs = t; }
    else if (t - donMs > 2500) {
      Log.println(F("Donemiyor, istasyona cok yakin: 12 cm geri cekiliyor."));
      yYerX = yPx - 0.12f * cosf(y); yYerY = yPy - 0.12f * sinf(y);
      geride = true; donMs = t;
      tIntegral = 0;
      sonKomutMs = t;
      return;
    }
  } else yYerVar = false;

  // Kenar yöntemi
  switch (yDurum) {
    case Y_ARA:
      if (ikisi) {
        yOturmaMs = 0;
        // Aralığın içindeyiz: kenarı ölçebilmek için önce dışına çık
        hedefDonus = yYon * yavas;
        if (fabsf(yon - yBasYon) > Y_TARAMA_MAX)
          yanasmaIptal("sol ve sag her yonden goruyor, alicilarin arasina siyah perde koy");
      } else if (taraf != 0) {
        // Yalnız bir yan görüyor: hemen o tarafa dön, kısa süre emin olunca ölçmeye başla
        hedefDonus = taraf * yavas;
        if (yOturmaMs == 0) yOturmaMs = t;
        if (t - yOturmaMs < Y_EMIN_MS) break;
        yYon = taraf;
        yIlk = taraf > 0 ? 0 : 1;
        yKenarVar = false;
        yBasYon = yon;
        yDeneme++;
        yanasmaDurumu(Y_OLC);
      } else {
        yOturmaMs = 0;
        // Hiç sinyal yoksa hızlı dön. Yalnız orta alıcı görüyorsa yavaş dön, yoksa yan alıcı istasyonu kaçırıyor.
        hedefDonus = yYon * yavas * (yanGorur[Y_ORTA] || yOrta > 0.5f ? 1.0f : 2.0f);
        if (fabsf(yon - yAraBas) > Y_ARAMA_MAX) {
          // Bir tur döndük, güçlü sinyal yok: haritadaki en güçlü yönü dene
          float h;
          if (!yEnGucluYon(yon, h)) { yanasmaIptal("tam tur dondu, istasyon bulunamadi"); break; }
          yDeneme++;
          yGenis = 0;   // kenarlar ölçülmedi: yaklaşırken sol/sağ düzeltmesi yapılmaz
          yHedef = h + yEksen;
          if (yKalibre) { yanasmaIptal("kalibrasyon olmadi, sinyal zayif. Istasyona yaklastirip yeniden dene"); break; }
          Log.printf("Sinyal zayif, en guclu yon secildi: %+.0f derece donecek (esik %u paket)\n", yHedef - yon, yAc);
          yanasmaDurumu(Y_DON);
        }
      }
      break;

    case Y_OLC: {
      // Dönülen taraftaki yan (yIlk) zaten görüyor. Öbür yanın görmeye başladığı yön ile yIlk'in bıraktığı yön
      // aralığın iki kenarıdır. İkisi hiç birlikte görmüyorsa aradaki boşluğun kenarlarıdır; ortası yine istasyondur.
      hedefDonus = yYon * yavas;
      uint8_t obur = 1 - yIlk;
      if (!yKenarVar && yanGorur[obur]) { yKenarVar = true; yKenar = yanIlkYon[obur]; }
      float donulen = fabsf(yon - yBasYon);
      if (yKenarVar && !yanGorur[yIlk]) yOlcumBitti(yanSonYon[yIlk]);
      else if (!yKenarVar && !yanGorur[yIlk] && fabsf(yon - yanSonYon[yIlk]) > Y_BOSLUK_MAX)
        yanasmaIptal("yalniz bir yan goruyor. Ters donuyorsa: set yn_ters -1 (simdi -1 ise 1). Degilse obur aliciya bak");
      else if (donulen > Y_TARAMA_MAX)
        yanasmaIptal("sol ve sag her yonden goruyor, alicilarin arasina siyah perde koy");
      break;
    }

    case Y_DON: {
      hedefDonus = yYonTut(yon);
      if (fabsf(yHedef - yon) > Y_TOLERANS) { yOturmaMs = 0; break; }
      if (yOturmaMs == 0) yOturmaMs = t;
      if (t - yOturmaMs < Y_OTURMA_MS) break;
      if (yKalibre) {
        Log.printf("Eksen kalibre edildi ve kaydedildi: %+.1f derece\n", yEksen);
        yBitir();
        break;
      }
      // Eksen ayarı aralığın kenarına yakınsa ya da ortak görüş yoksa hedefte tek yanın görmesi normaldir
      bool ortak = fabsf(yEksen) < 0.5f * yGenis - 4.0f;
      if (ikisi || (!ortak && sessiz < 500)) yYaklasBasla();
      else if (ortak && taraf != 0) yDuzelt(taraf, yon);
      else if (t - yOturmaMs > Y_BOS_YON_MS) yYenidenOlc(yon, "hedef yonde sinyal zayif ya da yok");
      break;
    }

    case Y_YAKLAS: {
      hedefDonus = yYonTut(yon);
      float yol = yYol();
      if (yDuz) {   // pinin karşısından dik gidiş: yön enkoderden tutulur, IR düzeltmesi yapılmaz
        hedefHiz = A.yn_yon * yHizSec(yYuzeUzaklik());
        bool c = yCarpti(t);
        if (A.yn_kapat > 0.5f && A.yn_cek < 0.5f && yCarpmaAni()) { if (!yYanDuzelt(t, 0)) yBirak(); break; }
        if (A.yn_cek < 0.5f && !yKalibre && yYeniDegdi()) { if (!yYanDuzelt(t, 0)) yDegisteBirak(); break; }
        if (c) { hedefHiz = 0; if (!yYanDuzelt(t, 0)) yaslanBasla(); }
        else if (yYanKontrol(t)) break;
        else if (yYuzeUzaklik() < (yDegdi ? -0.08f : -0.45f)) { yNorVar = yElVar = yArama = false; yGeriBasla("istasyon beklenen yerde degil"); }
        break;
      }
      if (sessiz > Y_KAYIP_DUR_MS) {   // sinyal yok: dur, bekle, gelmezse yeniden ara
        // İstasyonun dibinde alıcılar vericiyi göremeyebilir: durmadan önce dayanmış mı diye bak
        if (yOturmaMs == 0) {
          yOturmaMs = t;
          if (t - yDayanMs > 1500 && yDayandi(t)) break;
        }
        // Yol aldıktan sonra hiçbir alıcı görmüyorsa robot istasyonun yanından geçiyordur. Olduğu yerde dönüp aramak
        // istasyona çarptırıyordu: hangi yanda kaldığını son paketlerden bul, geri çekilip yana kay.
        if (sessiz > 2200 && yol - yYakYol > 0.15f) {
          if (!yYanDuzelt(t, 0)) yGeriBasla("istasyonun yanindan gecti");
          break;
        }
        if (sessiz > Y_KAYIP_ARA_MS) yYenidenOlc(yon, "sinyal kesildi");
        break;
      }
      if (yOturmaMs) { yOturmaMs = 0; yDayanMs = t; yDayanYol = yol; }   // sinyal geri geldi
      bool ortak = fabsf(yEksen) < 0.5f * yGenis - 4.0f;
      // Yön düzeltmesi ilerlerken yapılır: istasyonun dibinde durup dönmek pinlere yandan yük bindiriyordu
      // Bir yan 0.6 s paket almadıysa istasyon öbür yandadır: yavaşlayıp ikisi de görene kadar o yana dön
      // İlk gelişte uzaklık bilinmez. Ortak görüş genişse robot istasyonun dibinde değildir, ilk 10 cm hızlı gidilir.
      hedefHiz = A.yn_yon * yHizSec(yGenis > 45.0f ? 0.16f - (yol - yYakYol) : 0);
      bool sg = yanMs[0][0] && t - yanMs[0][0] < 600, gg = yanMs[1][0] && t - yanMs[1][0] < 600;
      // İlerlemeyi durdurup döner: giderken dönünce istasyona varana kadar yetişemiyor, köşeye yanaşıyordu.
      // Yalnız yolun başında: dibe gelince tek alıcının kaybetmesi 1-2 cm kaçıklıktan olur, dönmek robotu yan döndürür
      if (ortak && sg != gg && t - yDurumMs > 1200 && yol - yYakYol < 0.10f) {
        yOrtala = sg ? 1 : -1;
        hedefHiz = 0;
        hedefDonus = yDereceden(yOrtala * 8.0f);
        yHedef = yon;
        ySeyir = false; yCarpMs = 0; yDegSay = 0; yHizOrt = 0;
        yDayanMs = t; yDayanYol = yol;
        if (fabsf(yHedef - yYakHedef) > Y_SAPMA_MAX) yYenidenOlc(yon, "sol ve sag esitlenemedi");
        break;
      }
      if (yOrtala && sg && gg) {   // öbür yan da görmeye başladı: aralığın kenarındayız, ortasına kadar dön
        yHedef = yon + yOrtala * constrain(0.4f * yGenis, 1.0f, 8.0f);
        yOrtala = 0;
      }
      if (fabsf(yHedef - yon) > 2.5f && t - yDurumMs > 300) hedefHiz = 0;   // önce dön, sonra git
      if (A.yn_kapat > 0.5f) {
        bool c = yCarpti(t);
        if (A.yn_cek < 0.5f && yCarpmaAni()) { if (!yYanDuzelt(t, 0)) yBirak(); break; }
        if (A.yn_cek < 0.5f && !yKalibre && yYeniDegdi()) { if (!yYanDuzelt(t, 0)) yDegisteBirak(); break; }
        if (c) { hedefHiz = 0; if (!yYanDuzelt(t, 0)) yaslanBasla(); break; }
      }
      if ((ortak || yGenis < 24.0f) && yYanKontrol(t)) break;
      if (yol - yYolBas > Y_YOL_MAX) { yanasmaIptal("en uzun yol gidildi, istasyona varilamadi"); break; }
      if (t - yDayanMs > Y_DAYANMA_MS) {
        if (yDayandi(t)) break;
        yDayanMs = t;
        yDayanYol = yol;
      }
      break;
    }

    case Y_YERLESTI:
      if (!yKontakta() && t - yDurumMs > 1000) {
        // Kontak koptu (robot itildi ya da kaydı): aynı yönde yeniden yaklaş
        Log.println(F("Sarj kontagi koptu, tekrar yaklasiyor."));
        yHedef = yon;
        yYolBas = yYol();
        yBaslangicMs = t;
        yYaklasBasla();
      }
      break;
  }
  sonKomutMs = millis();  // yanaşma kendi komutunu üretir (1 s zaman aşımına düşmesin)
}

// ---------------- İstasyonda motor kesme ve ayrılma ----------------
// Robot dik dururken motorlar kesilirse geriye de düşebilir. Bu yüzden önce hedef eğim yavaşça istasyona doğru
// verilir, gövde istasyona dayanınca motorlar kesilir.
void yaslanBasla() {
  float yon = yRobotYonu(), sap = yon - yHedef;
  yDegYon = yHedef;
  yDegMs = millis();
  yYasBas = A.vki * vIntegral;   // hız döngüsünün o anki dengesi: geçiş sarsmasın
  yYasYol = fmaxf(yYol(), yEnIleri);   // robot değince geri sektiyse asıl temas yeri en ileri noktadır
  yBasEgim = 0;
  yDurduMs = 0;
  hedefHiz = hedefDonus = 0;
  tIntegral = 0;
  // Köşeden değdiyse robot takılan tekerin çevresinde sapmıştır: aynı yöne dönmeye devam edince öbür köşe de değer
  // ve durur. Sonra ters yöne dönüp öbür sınırı bulur; ikisinin ortası istasyon yüzüne tam dik yöndür.
  yParYon = sap >= 0 ? 1 : -1;
  yParBitti = yDurum != Y_YAKLAS || yKontakta() || yNorVar || !yParGerek;
  yParFaz = yParSay = 0;
  yDayandiMi = false;
  yYasYon = yParSonYon = yon;
  yParMs = millis();
  yDegSay = 0;
  yTuttu = false;
  Log.printf("Istasyona degdi (sapma %+.1f derece), %s.\n", sap, yParBitti ? "yaslaniyor" : "yaslanip yokluyor");
  yanasmaDurumu(Y_YASLAN);
}

// Değdiği an sakinse motorları bırak. Çarpıp geri sekiyorsa bırakma: önce yaslansın, yoksa gövde boşluğa düşüyor.
void yDegisteBirak() {
  bool sakin = fabsf(0.5f * (vSol + vSag)) < Y_BIRAK_HIZ && fabsf(aciHizi) < Y_BIRAK_DON;
  if (sakin) yBirak(); else yaslanBasla();
}

// ---------------- Pine oturma ----------------
void yKonumGuncelle() {
  float a = konumSol(), b = konumSag();
  float ds = A.yn_yon * 0.5f * ((a - yPoSol) + (b - yPoSag)) * PI * A.teker_cap;   // + istasyona doğru
  yPoSol = a; yPoSag = b;
  float y = yRobotYonu() * PI / 180.0f;
  yPx += ds * cosf(y); yPy += ds * sinf(y);
}
// İstasyonun önü: robot çarpıp geri sektiyse şu an durduğu yer değil, vardığı en ileri nokta
void yDegmeYeri() {
  float g = constrain(yEnIleri - yYol(), 0.0f, 0.15f), h = yRobotYonu() * PI / 180.0f;
  yCx = yPx + g * cosf(h);
  yCy = yPy + g * sinf(h);
}
float yYanKonum() { float n = yNor * PI / 180.0f; return -yPx * sinf(n) + yPy * cosf(n); }   // + sol
float yYuzeUzaklik() { float n = yNor * PI / 180.0f; return (yCx - yPx) * cosf(n) + (yCy - yPy) * sinf(n); }

// IR ile ölçülen yönden pinin istasyon yüzündeki yerini bul (verici pinin tam üstünde)
bool yPinHesapla(float yon) {
  float b = remainderf(yon - yNor, 360.0f), d = yYuzeUzaklik() + Y_ON;
  if (fabsf(b) > 55.0f || d < 0.10f) return false;
  yEl = yYanKonum() + d * tanf(b * PI / 180.0f) - A.yn_yon * A.yn_kay;
  yElVar = true;
  yDesenNo = 0;
  Log.printf("Pin yeri: %+.1f cm yanda, %.0f cm onde\n", 100.0f * (yEl - yYanKonum()), 100.0f * d);
  return true;
}

void yKonumBasla() {
  yKonHedef = yEl + Y_DESEN[yDesenNo];
  yKonAdim = 0;
  yHedef = yRobotYonu();
  yanasmaDurumu(Y_KONUM);
}

void yGeriBasla(const char* neden) {
  if (++yOturDeneme > Y_OTUR_MAX) { yanasmaIptal("3 denemede pin tutmadi. Dengede bekliyor, eldivenle surebilirsin"); yOtoBitir(); return; }
  Log.printf("Geri cekiliyor (%u. deneme): %s\n", yOturDeneme, neden);
  yBaslangicMs = millis();
  yDeneme = yDuzeltme = yYasDeneme = 0;
  yYolBas = yYol();
  if (yElVar && ++yDesenNo >= Y_DESEN_ADET) yNorVar = yElVar = yParGerek = false;   // yön yanlış ölçülmüş olabilir, baştan
  yHedef = yNorVar ? yNor + 360.0f * roundf((yRobotYonu() - yNor) / 360.0f) : yRobotYonu();
  vIntegral = tIntegral = 0;
  yGeriYol0 = yYol();
  yMiknatis = false;
  yOynatMs = 0; yOynatSay = 0;
  yanasmaDurumu(Y_GERI);
}

void yGeriAdimi(uint32_t t, float yon) {
  float uzak = yNorVar ? yYuzeUzaklik() : yYolBas - yYol();
  hedefDonus = yYonTut(yon);
  // Mıknatıs tutuyorsa robot asılsa da kımıldamaz. Asılmayı sürdürünce pini koparıp kendini fırlatıyordu (30 Aralık
  // 03:23): pin yerinde demektir, geri yaslanıp motorları kes ve orada kal.
  if (yOynatMs) {
    uint32_t g = t - yOynatMs;
    if (fabsf(yYol() - yGeriYol0) > 0.05f) { yOynatMs = 0; yMiknatis = false; }   // koptu: geri çekilmeye devam
    else if (g < Y_OYNAT_MS) {
      hedefHiz = A.yn_yon * 0.05f;   // hafifçe istasyona doğru
      // yarım, tam, tam, yarım: başladığı yöne döner
      uint32_t k = (g + Y_OYNAT_YARIM / 2) / Y_OYNAT_YARIM;
      hedefDonus = yDereceden((k & 1) ? -Y_OYNAT_DON : Y_OYNAT_DON);
      return;
    } else { yOynatMs = 0; yaslanBasla(); return; }
  }
  // Pinin kablosunda 2 cm kadar pay var: robot o kadar geri gelip durabilir
  if (t - yDurumMs > 2500 && t - yDurumMs < 6000 && yDegdi && fabsf(yYol() - yGeriYol0) < 0.030f) {
    Log.println(F("Miknatis tutuyor: geri cekilmiyor, yaslanip burada kaliyor."));
    yMiknatis = true;
    yaslanBasla();
    return;
  }
  if (uzak < Y_GERI_YOL && t - yDurumMs < 12000) { hedefHiz = -A.yn_yon * 0.35f; return; }
  yDuz = false;
  if (yNorVar && yElVar) yKonumBasla();
  else yAramaBasla(yon);
}

// Pinin karşısına geç: hafif çapraz git, yana kayma bitince yüze dik dön, dik yanaş
void yKonumAdimi(uint32_t t, float yon) {
  float dik = yNor + 360.0f * roundf((yon - yNor) / 360.0f);
  float yan = yKonHedef - yYanKonum(), yer = yYuzeUzaklik() - 0.06f;
  if (t - yDurumMs > 40000) { yNorVar = yElVar = yArama = false; yGeriBasla("pinin karsisina gecemedi"); return; }
  if (yKonAdim == 0) {   // yön seç
    if (fabsf(yan) < 0.004f) { yHedef = dik; yKonAdim = 3; yOturmaMs = 0; }
    else if (yer < 0.04f) { yHedef = dik; yKonAdim = 4; }
    else {
      float a = atan2f(fabsf(yan), 0.8f * yer) * 180.0f / PI;
      yHedef = dik + (yan > 0 ? 1.0f : -1.0f) * fminf(a, 50.0f);
      yKonAdim = 1;
    }
  }
  hedefDonus = yYonTut(yon);
  bool dondu = fabsf(yHedef - yon) < 1.5f;
  if (!dondu) yOturmaMs = 0;
  else if (yOturmaMs == 0) yOturmaMs = t;
  bool oturdu = dondu && t - yOturmaMs > 500;
  if (yKonAdim == 1) {   // çapraz yöne dön
    if (oturdu) yKonAdim = 2;
  } else if (yKonAdim == 2) {   // yana kayma bitene kadar git
    hedefHiz = A.yn_yon * yHizSec(fminf(yer, 2.0f * fabsf(yan) + 0.05f));
    if (yan * (yHedef - dik) <= 0 || fabsf(yan) < 0.002f || yer < 0.0f) { yHedef = dik; yKonAdim = 3; yOturmaMs = 0; hedefHiz = 0; }
  } else if (yKonAdim == 3) {   // yüze dik dön ve denetle
    if (oturdu) {
      if (fabsf(yan) > 0.005f) { yKonAdim = 0; return; }
      Log.printf("Pinin karsisinda (yan hata %+.1f cm), dik yanasiyor.\n", 100.0f * yan);
      yDuz = true;
      yYaklasBasla();
    }
  } else {   // yer yok: geri çekil
    hedefHiz = -A.yn_yon * 0.35f;
    if (yYuzeUzaklik() > Y_GERI_YOL) yKonAdim = 0;
  }
}

// Yavaşça geri çek: pin tutuyorsa robot yerinden oynamaz
void yCekAdimi(uint32_t t) {
  float geri = yCekYol - yYol();
  hedefHiz = hedefDonus = 0;
  if (geri > Y_CEK_YOL || (t - yDurumMs >= Y_CEK_MS && geri > 0.006f)) {
    if (!yNorVar && !yParGerek) {   // ilk değiş: hemen yeniden değip istasyonun yüzüne dik yönü ölç
      yParGerek = true;
      Log.println(F("Pin tutmadi, yeniden degip yonu olcecek."));
      vIntegral = A.vki > 0 ? yYasBas / A.vki : 0;
      yHedef = yYakHedef;
      yYaklasBasla();
      return;
    }
    yGeriBasla("pin tutmadi");
    return;
  }
  if (t - yDurumMs < Y_CEK_MS) return;
  Log.printf("Pin tutuyor (cekince %.0f mm geldi).\n", 1000.0f * geri);
  yYasYol = yYol();
  yDurduMs = 0;
  yTuttu = yParBitti = true;
  yBasEgim = -Y_CEK_EGIM;
  yanasmaDurumu(Y_YASLAN);
}

void yaslanAdimi(uint32_t t) {
  float egim = (aci - A.ofset) * A.yn_yon, yon = yRobotYonu();   // egim + ise istasyona doğru
  if (!yParBitti && yKontakta()) { yParBitti = true; hedefDonus = tIntegral = 0; }
  if (!yParBitti && yDayandiMi) {
    if (yParFaz < 2) {
      hedefDonus = yParYon * Y_PARALEL_HIZ;
      if (fabsf(yon - (yParFaz ? yParA : yYasYon)) > Y_PARALEL_MAX || yYol() - yYasYol > 0.10f) {
        yNorVar = yElVar = false;
        yGeriBasla("obur kose istasyona degmedi");
        return;
      }
      if (t - yParMs < 600) return;
      float fark = fabsf(yon - yParSonYon);
      yParSonYon = yon;
      yParMs = t;
      if (fark >= 1.0f || ++yParSay < 2) return;
      yParSay = 0;
      tIntegral = 0;
      if (yParFaz == 0) yParA = yon;
      else yHedef = 0.5f * (yParA + yon);
      yParYon = -yParYon;
      yParFaz++;
      yOturmaMs = t;
      return;
    }
    hedefDonus = yYonTut(yon);
    if (fabsf(yHedef - yon) > 1.0f && t - yOturmaMs < 3000) return;
    yParBitti = true;
    hedefDonus = tIntegral = 0;
    yYasYol = yYol();
    yNor = yHedef; yNorVar = true;
    Log.printf("Istasyon yuzune dik yon bulundu (+-%.0f derece bosluk), %+.0f derece dondu.\n", fabsf(yHedef - yParA), yon - yYasYon);
  }
  // Çekme denemesi kapalıysa bekleme: istasyonun dibinde öne eğildiği ilk an motorları bırak
  if (A.yn_cek < 0.5f) {
    if (t - yDurumMs > 5000) {
      yDegdi = true;
      if (yMiknatis) yBirak(); else yYanGeri(0, "istasyona yaslanamadi");
      return;
    }   // dayanıp itmeyi sürdürme
    float v = A.yn_yon * 0.5f * (vSol + vSag);
    bool d = egim > 0.6f && v > -0.08f && v < 0.20f && A.yn_yon * aciHizi > -4.0f && fabsf(aciHizi) < Y_BIRAK_DON && yYol() > yYasYol - 0.012f;
    yDegSay = d ? yDegSay + 1 : 0;
    if (yDegSay >= 3) { yBirak(); return; }
    // Robot istasyonun önünde 1-2 cm ileri geri sekip hiç durulmuyorsa, yavaşça ileri gelip değmek üzereyken bırak:
    // kalan hızıyla gövde desteğe yaslanır.
    if (t - yDurumMs > 1200 && v > 0.05f && v < 0.45f && egim > 0.3f && egim < 1.6f && fabsf(aciHizi) < 15.0f &&
        yYol() > yYasYol - 0.006f) { yBirak(); return; }
  }
  // Önünde istasyon yokken eğik duran robot hızlanır. Hem eğik hem hareketsizse gövdesi istasyona dayanıyordur.
  bool durdu = egim >= 0.5f * A.yn_yasla && fabsf(0.5f * (vSol + vSag)) < 0.2f;
  if (!durdu) yDurduMs = 0;
  else if (yDurduMs == 0) yDurduMs = t;
  bool cekDene = A.yn_cek > 0.5f && !yKontakta() && !yTuttu;
  if (durdu && t - yDurduMs >= (cekDene || yKontakta() ? Y_DURDU_MS : 1000)) {
    yYasDeneme = 0;
    if (!yParBitti && !yKontakta()) {   // gerçekten dayandı: şimdi iki yana yokla
      yDayandiMi = true;
      yParMs = t; yParSonYon = yYasYon = yon;
      yYasYol = yYol();
      yDurduMs = 0;
      return;
    }
    if (cekDene) {
      // Gerilim yok: pin tutmuş ama ölçülemiyor olabilir. Çekerek dene.
      yDegmeYeri();
      yCekYol = yYol();
      yanasmaDurumu(Y_CEK);
      return;
    }
    if (A.yn_cek < 0.5f) { yBirak(); return; }   // şarj denetimi orada: pin tutmadıysa kalkıp yeniden dener
    bool olculur = yOlculur() && yKontakta();
    motorDurdur();
    yBitir();
    durum = SARJDA;
    yKopmaMs = yCikMs = 0;
    ySarjOlculur = olculur;
    Log.printf("SARJDA: robot istasyona yaslandi (%.1f derece), motorlar kesildi. Pil %.2f V. Ayirmak icin: cik\n", egim, pilVoltaji());
    yPilMs = t;
    if (!olculur) Log.println(F("Sarj gerilimi gorunmuyor, sarjin basladigini isiktan kontrol et."));
    return;
  }
  if (yYol() - yYasYol < Y_YASLAN_YOL && t - yDurumMs < Y_YASLAN_MAX_MS + 10000) return;
  // Eğilince ilerliyorsa önünde istasyon yok: yanlış alarm. Geri çekilmeden aynı yöne devam et.
  if (yYol() - yYasYol >= Y_YASLAN_YOL && !yTuttu) {
    Log.println(F("Onu bos, yaklasmaya devam."));
    yHedef = yon;
    vIntegral = A.vki > 0 ? yYasBas / A.vki : 0;
    yYaklasBasla();
    return;
  }
  if (yYol() - yYasSonYol > 0.10f) yYasDeneme = 0;
  yYasSonYol = yYol();
  if (++yYasDeneme >= Y_YASLAN_DENEME) { yGeriBasla("yaslanamadi"); return; }
  Log.println(F("Yaslanamadi, tekrar yaklasiyor."));
  yHedef = yon;
  yYaklasBasla();
}

// disDongu() içinden: yaslanırken ve istasyondan kalkarken hedef eğimi belirler
// ---------------- İstasyondan ayrılma ----------------
// 04:25'te eldivenle geri çekerken eğim saniyede ancak 0,3 derece arttı, 14 s'de 5 derece oldu ve mıknatıs bırakmadı.
// Burada çekiş hızla artar. Pin bırakıp robot hareketlenince çekiş hemen sıfırlanır ki robot savrulmasın.
// 3 saniyede kopmazsa tekerler ters yönlere de döner: pin yana kayınca mıknatıs daha kolay bırakır.
const float Y_CIKIS_DON = 15.0f;       // derece/s
const uint32_t Y_CIKIS_YARIM = 700;    // ms: bir yöne dönme süresi
const uint32_t Y_CIKIS_DUZ_MS = 3000;
const uint32_t Y_CIKIS_MS = 12000;
const float Y_CIKIS_ARTIS = 2.5f;      // derece/s
const float Y_CIKIS_EGIM = 7.0f;       // derece, en çok
float yCikisEgim = 0;
float yCikisYol = 0;
void yCikisBasla() {
  yCikisYol = yYol();
  yBaslangicMs = millis();
  yCikisEgim = 0;
  vIntegral = tIntegral = 0;
  yanasmaDurumu(Y_CIKIS);
}
void yCikisAdimi(uint32_t t) {
  uint32_t g = t - yDurumMs;
  float geri = yCikisYol - yYol();
  if (geri > 0.030f || (geri > 0.012f && -A.yn_yon * 0.5f * (vSol + vSag) > 0.25f)) {
    Log.printf("Pin birakti (%.1f s), uzaklasiyor.\n", g / 1000.0f);
    yBitir();
    yOtoHak = 0;
    vIntegral = tIntegral = 0;
    hareketBaslat(H_DUZ, -A.yn_yon * fmaxf(A.yn_cik_m - geri, 0.05f));
    return;
  }
  if (g > Y_CIKIS_MS) {
    Log.println(F("Pin birakmadi. Robotu elle ayir ya da eli yeniden geri eg."));
    yBitir();
    yOtoHak = 0;
    vIntegral = tIntegral = 0;
    return;
  }
  hedefHiz = 0;
  uint32_t k = (g + Y_CIKIS_YARIM / 2) / Y_CIKIS_YARIM;
  hedefDonus = g < Y_CIKIS_DUZ_MS ? 0 : yDereceden((k & 1) ? -Y_CIKIS_DON : Y_CIKIS_DON);
}

void yaslanmaUygula() {
  uint32_t t = millis();
  if (yDurum == Y_CIKIS) {
    float v = A.yn_yon * 0.5f * (vSol + vSag);   // + istasyona doğru
    yCikisEgim = fminf(yCikisEgim + Y_CIKIS_ARTIS * DT * DIS_DONGU_BOLEN, Y_CIKIS_EGIM);
    hedefAci = -A.yn_yon * (yCikisEgim + A.vkp * v);
    hedefAci = constrain(hedefAci, -Y_CIKIS_EGIM, Y_CIKIS_EGIM);
    vIntegral = 0;
    return;
  }
  if (yDurum == Y_YASLAN || yDurum == Y_CEK) {
    // Bastırma ve çekme hız sınırlıdır: eğim ancak robot durdukça büyür, robot hızlanırsa azalır. Sabit eğim
    // verilince robot istasyona koşup çarpıyor ve 10 cm geri sekiyordu.
    float v = A.yn_yon * 0.5f * (vSol + vSag);   // + istasyona doğru
    if (yDurum == Y_YASLAN) {
      // Eğim yalnız robot istasyona dayalı ve duruyorken artar. Geri sektiyse sıfırlanır, robot yavaşça geri gelir.
      // Sekme sırasında da artınca robot kendini tekrar ileri atıyor ve durmadan çarpıyordu.
      const float dt = DT * DIS_DONGU_BOLEN;
      bool dayali = fabsf(v) < 0.10f && yYol() > yYasYol - 0.012f;
      if (dayali) yBasEgim = fminf(yBasEgim + 1.2f * dt, A.yn_yasla);
      else yBasEgim -= constrain(yBasEgim, -6.0f * dt, 6.0f * dt);
      hedefAci = yYasBas + A.yn_yon * (A.vkp * (Y_BAS_HIZ - v) + yBasEgim);
    } else {   // çekme: bastırmadan geriye eğilmeye yavaş geçiş, ani hareket tutan pini de koparıyor
      float p = constrain((t - yDurumMs) / (0.8f * Y_CEK_MS), 0.0f, 1.0f);
      float ilk = A.vkp * Y_BAS_HIZ + yBasEgim;
      hedefAci = yYasBas + A.yn_yon * (ilk * (1.0f - p) - Y_CEK_EGIM * p + A.vkp * (-0.10f * p - v));
    }
    hedefAci = constrain(hedefAci, -A.max_egim, A.max_egim);
    vIntegral = 0;
  } else if (yKalkMs) {
    float p = (t - yKalkMs) / (float)Y_KALK_MS;
    if (p >= 1.0f) {
      yKalkMs = 0;
      yCikisBasla();
      return;
    }
    hedefAci = yYasBas * (1.0f - p);
    vIntegral = tIntegral = 0;
  }
}

// İstasyona yaslanmış robotu bulunduğu eğimden başlayarak yumuşakça doğrult, sonra uzaklaş
void sarjdanKalk() {
  if (durum != SARJDA) return;
  float egim = aci - A.ofset;
  if (fabsf(egim) > BASLAMA_ACISI) {
    Log.printf("Egim %.1f derece, bu acidan kalkamaz. Robotu elle ayir.\n", egim);
    return;
  }
  aIntegral = vIntegral = tIntegral = 0;
  hedefHiz = hedefDonus = rampHiz = rampDonus = 0;
  donusCikis = u = 0;
  hareket = H_YOK;
  yYasBas = hedefAci = egim;
  yKalkMs = millis();
  yOtoHak = 0;   // ayrılınca kendiliğinden geri dönmesin
  durum = DENGE;
  motorEtkin(true);
  Log.println(F("Istasyondan ayriliyor: once dogruluyor, sonra uzaklasiyor."));
}

// disDongu() içinden 50 Hz: motorlar kapalı, robot istasyonda
void sarjModuAdimi() {
  if (durum != DENGE) yKalkMs = 0;
  if (durum != SARJDA) return;
  uint32_t t = millis();
  // Pil gerilimi şarj başlayınca yükseliyor mu: pinin tuttuğunu buradan anlayabilmek için ilk 20 s kaydedilir
  if (yPilMs && t - yPilMs >= 2000) {
    yPilMs = t;
    Log.printf("istasyonda pil %.2f V, sarj girisi %.2f V\n", pilVoltaji(), sarjVoltaji());
    if (++yPilSay >= 10) { yPilMs = 0; yPilSay = 0; }
  }
  if (fabsf(aci - A.ofset) > DEVRILME_ACISI) {
    durum = DEVRIK;
    Log.println(F("! Robot istasyondan devrildi."));
    return;
  }
  if (sarjda() && yKontakGuvenilir) ySarjOlculur = true;   // pinler sonradan oturduysa kopmayı izlemeye başla
  if (sarjda() || !ySarjOlculur) yKopmaMs = 0;
  else if (yKopmaMs == 0) yKopmaMs = t;
  else if (t - yKopmaMs > 1500) {
    durum = BEKLE;   // istasyondan çekildi: motorlar kapalı kalır, dengeyi kullanıcı başlatır
    Log.println(F("Robot istasyondan ayrildi, motorlar kapali. Denge icin BOOT ya da 'basla'."));
    return;
  }
  // Eldivenle ayırma: istasyonun ters yönündeki komut ELDIVEN_IPTAL_MS sürerse
  Command cikis = yanasmaCikisYonu();
  if (!eldivenAktif(ELDIVEN_ZAMAN_ASIMI_MS) || eldivenKomut() != cikis) yCikMs = 0;
  else if (yCikMs == 0) yCikMs = t;
  else if (t - yCikMs > ELDIVEN_IPTAL_MS) { yCikMs = 0; sarjdanKalk(); }
}

// ---------------- Kendiliğinden başlama ----------------
// Yeni bir görev başladı (denge başlatıldı ya da eldivenle hareket edildi): deneme hakkını yenile
void yOtoYenile() { yOtoHak = Y_OTO_HAK; }
void yOtoBitir() { yOtoHak = 0; }   // eldivenle yeniden sürülene kadar kendiliğinden başlama
// İstasyondan uzaklaştıran eldiven yönü
Command yanasmaCikisYonu() { return A.yn_yon >= 0 ? Command::Backward : Command::Forward; }

void yOtoAdimi() {
  static bool dinliyor = false;
  static uint32_t bosMs = 0, pencereMs = 0;
  bool elHareket = eldivenAktif(ELDIVEN_ZAMAN_ASIMI_MS) && eldivenKomut() != Command::Stop;
  bool uygun = A.yn_oto >= 1.0f && yOtoHak > 0 && durum == DENGE && yDurum == Y_YOK && test == T_YOK &&
               hareket == H_YOK && !yKalkMs && !elHareket && fabsf(hedefHiz) + fabsf(hedefDonus) < 0.01f;
  if (!uygun) {
    if (dinliyor && yDurum == Y_YOK && test != T_IR) irKapat();
    dinliyor = false;
    return;
  }
  uint32_t t = millis();
  uint16_t s, o, g, d;
  if (!dinliyor) {
    dinliyor = true;
    irAc();
    irSayilariAl(s, o, g, d);
    bosMs = pencereMs = t;
    return;
  }
  if (t - pencereMs < Y_GORUR_MS) return;
  pencereMs = t;
  irSayilariAl(s, o, g, d);
  if (t - bosMs < (uint32_t)(A.yn_oto * 1000.0f)) return;
  if (max(s, max(o, g)) < Y_OTO_PAKET) return;
  yOtoHak--;
  Log.printf("Istasyon goruldu (sol %u orta %u sag %u), yanasma kendiliginden basliyor.\n", s, o, g);
  yanasmaBaslat();
}

void yanasmaDurumYaz(Stream& s) {
  yEksenOku();
  s.printf("Yanasma: %s", Y_AD[yDurum]);
  if (yDurum != Y_YOK)
    s.printf("  %lu s  sol %.1f orta %.1f sag %.1f paket/s", (unsigned long)((millis() - yBaslangicMs) / 1000), ySol,
             yOrta, ySag);
  s.printf("  yontem %s  eksen %+.1f derece  sarj girisi %.2f V (%s)\n", A.yn_v7 > 0.5f ? "V7" : "kenar", yEksen, sarjVoltaji(), sarjda() ? "kontakta" : "kontak yok");
}
