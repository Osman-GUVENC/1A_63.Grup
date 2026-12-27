# Sınırlı tamponlarda üretici ve tüketici eşzamanlaması

**Osman GÜVENÇ · B241210018 · 1A · 63. Grup**  
Sakarya Üniversitesi, Bilgisayar Mühendisliği · İşletim Sistemleri · 2026–2027 Güz

## Derleme ve ilk çalıştırma

Komutları Makefile'ın bulunduğu klasörde çalıştırın. Uygulama C11 ile yazılmıştır.
Linux için GCC, GNU Make ve POSIX iş parçacığı desteği gerekir.

```sh
make
./sistem config/ornek.cfg --sample
./sistem config/deney3.cfg --quiet
make clean
```

Windows x64 için MinGW-w64 ve GNU Make ile PowerShell örneği aşağıdadır.
Zig kullanılıyorsa ilk komuta `"CC=zig cc"` eklenebilir. Derleme ortamının bin klasörü
ve GNU Make'in kendi kitaplıkları erişilebilir olmalıdır.

```powershell
chcp 65001
mingw32-make
.\sistem.exe config\ornek.cfg --sample
.\sistem.exe config\deney3.cfg --quiet
```

Hızlı örnek 2 saniyedir. Ana deneyler ayrı ayrı 60 saniye sürer.
Seçenek verilmezse bütün üretim, tüketim, kilit ve bekleme olayları yazılır.
`--sample` ilk 100 normal kaydı saklar. `--quiet` normal kayıtları kapatır.
Deney kilitleri, çevrimler, kurtarma ve sonuçlar her kipte yazılır.
Çıktı UTF-8'dir. Başarılı işlem 0, çalışma hatası 1, geçersiz girdi 2 döndürür.

## Yapılandırma

| Tanım | Anlam |
| --- | --- |
| `A[6]`, `B[5]` | Kullanılacak tamponun kapasitesi, 1–1.000.000 |
| `t:60` | Ölçüm süresi, 1–86.400 saniye |
| `P1>A` | A'ya artan iş kimlikleri yazar |
| `A>C1` | A'dan okur ve işlemi bitirir |
| `A>C2>B` | A'dan okur, işleme süresi sonunda aynı kimliği B'ye iletir |
| `P1:10`, `C1:10` | Üretim aralığı veya işleme süresi, 1–60.000 ms |
| `deadlock:C1,C2` | İki ters yönlü aktarıcıyla başlangıçta bir defa kilitlenme oluşturur |

Her satırda tek tanım kullanılır. Boşluklar ve `//` ile başlayan yorumlar yok sayılır.
P ve C'den sonra 1–999999 arası kimlik yazılır. 3–64 çalışan tanımlanabilir.
Zamanı eksik bir çalışana uyarı verilerek 10 ms atanır. Bağlantı, süre ve
kapasite tekrarları ile tanımsız tamponlara yapılan bağlantılar reddedilir.
Bütün örnekler `config/` altındadır.

## Deneyler ve doğrulama

Python 3.9+ yalnızca otomasyon için gerekir. Ek paket gerekmez.

```sh
make test
make experiments
```

Windows'ta `python tests/check.py` ve `python tests/experiments.py` kullanılabilir.
İlk betik kısa koşularda FIFO sırasını, kapasiteyi, iş dengesini, hatalı girdileri,
çevrimli ve çevrimsiz beklemeyi denetler. İkinci betik beş deneyi sırayla çalıştırır
ve yeni bir `results/tarih-saat/` dizinine kaydeder. Toplam süre yaklaşık 5 dakikadır.
Raporun ölçümleri ve terminal çıktıları `docs/` altındadır.

| Dosya | Deney | Bağlantı |
| --- | --- | --- |
| deney1.cfg | Düşük yük | 2 üretici ve 2 tüketici, A kapasitesi 6 |
| deney2.cfg | Yüksek yük | 10 üretici ve 10 tüketici, A kapasitesi 20 |
| deney3.cfg | Kilitlenme | 4 üretici, 2 aktarıcı ve 3 son tüketici, A ve B kapasitesi 5 |
| deney4.cfg | Darboğaz | 4 yavaş üretici ve 10 tüketici, A kapasitesi 5 |
| deney5.cfg | Döngüsel bağımlılık | 2 üretici, A'dan B'ye 2, B'den A'ya 6 aktarıcı ve 2 son tüketici |

**Sonuçları okuma.** Yazma ve okuma sütunları tampon işlemleridir. Biten sütunu
tüketicinin bitirdiği işlem sayısıdır. Üreticinin işi yazma sütunundadır.
Verim yalnızca son tüketicilerin bitirdiği işlerin saniyelik hızıdır.
Okuma hızı ara okumaları da kapsar. Bekleme sayısı kesintisiz koşul bekleme
aralıklarını, çekişme sayısı bunların bariyer dışındakilerini gösterir.
Ortalama, toplam bloke süresinin bekleme sayısına bölümüdür. Uyku ile ilk
monitör girişinde geçen süre bu ölçüme dahil edilmez. Kilitlenme sıklığı
dakikadaki yeni çevrimli dönem sayısıdır. Kapanışta kuyruklar boşaltılmaz.
Üretilen işlerin toplamı tamamlanan, işlemdeki ve kuyruktaki işlerin toplamına eşittir.

## Kaynak dosyaları

- `src/main.c` başlangıcı, süreyi, kapanışı ve ölçüm özetini yönetir.
- `src/config.c` tanımları ayrıştırır ve denetler.
- `src/producer.c` ile `src/consumer.c` çalışan döngülerini içerir.
- `src/buffer.c` dairesel kuyruğu, bekleme sürelerini ve günlüklemeyi yönetir.
- `src/detector.c` bekleme grafiğini kurar, kapalı kümeleri sınar ve deney çiftini çözer.
- `src/system.h` ortak veri türlerini tanımlar.
- `src/common/utils.c` ve `utils.h` POSIX ve Windows çağrılarını ortak bir arayüzde toplar.

Denetleyici yaklaşık 10 ms arayla tarar. Kısa geçici beklemeler iki tarama arasında kalabilir.
Otomatik geri alma sadece üçüncü deneyin kontrollü kilit çifti içindir.
Diğer kalıcı çevrimler raporlanır ve süre bitiminde bekleyenler uyandırılır.
