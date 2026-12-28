# Dört Nefes: oyun tasarımı

> **27 Aralık 2026, gece: oyunun yönü değişti.** Hayatta kalma, tek halkla başlangıç ve elementlerin fiziği için yetkili belge [`docs/SURVIVAL.md`](SURVIVAL.md), kültürler için [`docs/CULTURES.md`](CULTURES.md). Çelişen yerde onlar geçerlidir (kimse ölmez, mallar yalnız sayılır, dört halk ilk günden vardır gibi ilkeler artık geçerli değil). Bu belgenin zanaat bölümü ve görünüm ilkeleri geçerlidir. Eski sakin sürüm `calm-1` etiketindedir.

> Oyunun dili İngilizcedir (27 Aralık 2026 kararı); adı **Four Breaths**. Buradaki Türkçe adlar tasarım dilidir, oyuncunun gördüğü adlar `docs/ENGLISH.md` içindedir.

Sakin ama elden bırakılmayan bir şehir kurma ve zanaat oyunu. Dört halk (ateş, su, toprak, hava) aynı vadide yeniden birlikte yaşamayı öğrenir; oyuncu Nefes Bekçisi olarak onlara yer açar, eşyalarını elleriyle yapar.

## Dört ilke

1. **Sakinlik.** Kaybetmek yok: kimse ölmez, kimse küsüp gitmez, borç yok, saldırı yok, geri sayım yok. Yıkılan yapı bedelini tam geri verir. Zaman durdurulabilir. Kötü seçim ceza değil, yalnız daha az neşe getirir.
2. **Merak.** Her an üç kanca açık durur: yarım kalmış bir keşif (defterdeki gölge resim ve ipucu), yarın gelecek biri (tekne, mektup, şenlik), bir sakinin isteği. Oyunu kapatırken akılda bir soru kalmalı.
3. **El işi.** Tarifler hazır verilmez, oyuncu maddeyi işleyerek bulur. Yaptığı çayı şehir içer, yaptığı feneri sokakta görür, yaptığı çanı duyar.
4. **Birbirine muhtaç dört kültür.** En iyi şeyler iki halkın bilgisinin birleştiği yerde çıkar.


## Halklar

| | Kor halkı (`kor`, ateş) | Akar halkı (`akar`, su) | Balkaya halkı (`kaya`, toprak) | Esin halkı (`esin`, hava) |
|---|---|---|---|---|
| Yer | güneydoğu, yanardağın altındaki bazalt setler | güneybatı, buzullu soğuk koy | kuzeybatı, aşı boyalı kanyon setleri | kuzeydoğu, bulut üstü solgun kayalıklar |
| Değer verdiği | sabır, kıvamında bırakmak | dinlemek, uyum | kök, emek, sofra | merak, hafiflik, söz |
| Huyu | titiz, sıcak, gururlu | sakin, az konuşan, nüktedan | gürültülü, cömert, inatçı | dalgın, meraklı, sözünü unutan |
| Yapı | **üçgen**: siyah taş kaide, dik ve sivri lal çatı, altın alev uçlu mahya, bakır baca | **yarım daire**: suyun içinde buz ve ak taştan yuvarlak ev, dalga gibi katlı kubbe, ay kapı, kanal | **kare**: sıkıştırılmış topraktan kalın duvarlı avlu, alçak ve geniş yeşim çatı, kayaya oyulmuş odalar | **çizgi ve disk**: uzun direkler üstünde açık köşk, şemsiye gibi ince safran çatılar, yelken, asma köprü (ayrıntı: `docs/MIMARI.md`) |
| Zanaat | cam, çelik, lak, fener, çay kavurma | tekne, dokuma, çivit, tuz, ilaç | porselen, taş, yeşim, pirinç, çay | uçurtma, kâğıt, çan, yün, tütsü |
| Renk | vermilyon #B8322A, kömür #2A2426, bakır #C77B45 | çivit #2F4A8C, sedef #D9DCE6, deniz #3E8FA6 | aşı #C98B45, yeşim #3E8C6A, kiremit #A8502F | krem #F3EAD6, firuze #3FA7A3, safran #E9A23B (yapıda; giyside yalnız ince çizgi, bkz. `docs/LOOKS.md`) |
| Çalgı ve hava | tel, boğuk davul, ateş çıtırtısı | su sesi, cam çubuk, derin üfleme | taş çan, büyük davul, kalın tel | boru, kaval, küçük çanlar |
| Büyüğü | **Orukan**, camcı kadın, 71, tek kaşıyla konuşur | **Nuvali**, tekne ustası, 64, sorulara soruyla cevap verir | **Dumae**, aşçı ve duvarcı kadın, 58, herkesi doyurur | **Pemso**, uçurtmacı, 77, her şeyi unutur ama rüzgârı hatırlar |

Ortadaki çayır herkesindir (`ortak`). Geçmiş: vadide bir Ortak Ocak vardı, dört nefes orada buluşurdu. Kavga olmadı, savaş olmadı; insanlar yalnızca birbirini dinlemeyi bıraktı, ocak söndü, herkes kendi yamacına çekildi. Oyun, dört inatçı yaşlının aynı kayıkla geri dönmesiyle başlar.

## Zaman

Bir gün 1x hızda 6 dakikadır (saat 00-24), hız: dur, 1x, 2x, 4x. Mevsim 5 gün, yıl 20 gün: ilkbahar, yaz, sonbahar, kış. Gece kısaltılmıştır ama güzeldir: pencereler ve fenerler yanar. Akşam 20:00'de **akşam mektubu**: günün özeti iki cümle ve yarının merak ettiren cümlesi. Sabah 07:00'de yeni sakinler ve ziyaretçiler gelir.

## Şehir

- Harita 128 x 128 kare; kare 2 metredir. Bütün vadi baştan görünür, ama uzak toprakların yapıları bağ ile açılır. Yapı her halkın her yerinde kurulabilir; kendi toprağında daha neşelidir. Zemin yerleştirirken kendiliğinden düzelir.
- **Yollar** çizilir, sakinler onları izler; yol yoksa da yürürler.
- **Mallar** tek ortak ambarda sayılır. Taşıma gösteridir, engel değildir. Para yoktur: ziyaretçiyle takas değeri üzerinden yapılır.
- **Yapı seviyeleri**: her halkın 3 evi, 6 iş yeri, 2-3 hizmet yapısı, 1 anıtı ve süsleri vardır (tam liste `data/buildings.json`).
- **Sakinler** adları, huyları, evi, işi, dostları olan kişilerdir. İhtiyaçları: yuva, sofra (çeşit), içecek, sıcaklık, huzur (müzik, süs, manzara), ustalık. Karşılanmayan ihtiyaç yalnız neşeyi artırmaz. Neşe üretimi hızlandırır ve yeni insan çeker. Oyuncu bir sakini seçip peşinden gezebilir.
- **Bağ**: her halkla 0-100. İstekler, şenlikler, hediyeler ve neşe artırır. Yeni yapı, teknik ve malzeme açar.

### Nefes alanı (yerleştirme bulmacası)

Her karede dört sayı vardır: ateş, su, toprak, hava. Doğa verir (yanardağ, koy, kanyon, doruk), yapılar yayar, uzaklıkla azalır. Bir yerde en güçlü iki nefes ikisi de 2'yi geçiyorsa **birleşim** doğar:

| Birleşim | Çift | Etkisi |
|---|---|---|
| Buhar | ateş + su | evlerde sıcaklık ve huzur |
| Kortaşı | ateş + toprak | iş yerleri hızlı |
| Kıvılcım | ateş + hava | keşif ipuçları, merak |
| Bereket | su + toprak | bahçe ve tarla verimli |
| Sis | su + hava | huzur, güzel sabahlar |
| Yankı | toprak + hava | müzik ve çanlar uzağa gider |
| **Dört Nefes** | dördü de 2+ | hepsi; ateşböcekleri belirir |

Bazı yapılar birleşim ister (kaplıca Buhar ister). Uygun değilse yapı yine kurulur, yalnız yarı güçte çalışır ve ne istediğini söyler.

## Zanaat (oyunun kalbi)

Üç katman vardır ve her biri öbürünü besler.

**1. Şehrin üretimi.** İş yerleri sabit tariflerle ham ve ara mal üretir (kum → cam hamuru, yün → iplik).

**2. Madde.** Zanaat Evi'nde oyuncu en çok 4 malı karıştırır ve üstüne teknik uygular. Maddenin sekiz özelliği vardır (0-10): sertlik, esneklik, ağırlık, sıcaklık (ısı tutma), ışıltı, tını, koku, öz (tat ve şifa). Bir de **hâli**: parça, toz, hamur, sıvı, lif, iplik, yaprak, gövde, akkor. Teknikler hâli ve özellikleri değiştirir; etki maddenin ailesine (taş, maden, kil, cam, ahşap, lif, post, bitki, reçine, su, tuz, yiyecek), kuvvete (1-3) ve **önceki işlemlere** bağlıdır. Sıra önemlidir: akkor çeliğe su vermek onu sertleştirir, soğuk çeliğe su vermek yalnız ıslatır.

| Ateş | Su | Toprak | Hava |
|---|---|---|---|
| tavla | su ver | döv | kurut |
| erit | demle | öğüt | üfle |
| fırınla | boya | yoğur | eğir |
| tütsüle | dondur | oy | doku |

İki halkın bağı yeterince güçlenince altı **birlik tekniği** açılır: damıt (Buhar), sırla (Kortaşı), çak (Kıvılcım), mayala (Bereket), çiyle (Sis), akort et (Yankı). Toplam 22 teknik.

Başarısızlık yoktur. "Kötü" sonuç da bir maddedir ve bir işe yarar: çatlayan porselen altınla birleştirilir, yanık şeker tütsü olur. Denemek bedava, geri almak sınırsızdır; mal ancak "Bitir" denince harcanır.

**Bileşikler**: belli karışım ve sıra adlı bir maddeye dönüşür (porselen, su çeliği, ay camı, bulut kâğıdı, taş çayı). En az 60 tane. Defterde önce gölge ve bir ipucu cümlesi olarak durur. **Özellikler**: eşiği geçen madde sıfat kazanır (şarkı söyleyen, gece parlayan, tüy gibi). En az 40 tane.

**3. Eşya.** Kalıp seçilir (çaydanlık, fener, uçurtma, rüzgâr çanı, kaftan, davul, kayık, tütsü, çorba, merhem...; en az 28), her parçası için bir madde konur. Her parça belli özellik ister; uyum 0-100 kalite verir: çırak işi, kalfa işi, usta işi, başyapıt. Parçaların nefesleri birleşip eşyaya birleşim gücü verir. Eşya adını özelliklerinden alır ("Şarkı Söyleyen Sis Çanı"), oyuncu değiştirebilir.

**Eşya şehre döner:** (a) bir isteği karşılar, (b) süs olarak sokağa konur ve özelliğine göre ışık, ses ya da koku yayar, (c) iş yerine alet olur ve onu hızlandırır, (d) **kalıba işlenir**: bir iş yeri o eşyayı sürekli üretir, halk onu kullanır, herkesin damak ve göz zevki farklıdır, (e) anıtların parçası olur.

## Hikâye

Beş bölüm, sonra sonsuz oyun. Her halkın toprağında uyuyan bir **Kaynak** vardır: buhar bacası, buz pınarı, söyleyen taş, yel kapısı. Uyandırmak için o halkın anıtı kurulur ve oyuncunun yaptığı başyapıt eşya konur. Kaynak uyanınca toprak gözle görülür biçimde değişir (ılık dereler, kuzey ışıkları, çağlayan, bulut köprüsü) ve müzik zenginleşir. Dördü uyanınca Ortak Ocak'ta **Dört Nefes Gecesi** olur. Anlatım kısa konuşmalar, istekler ve mektuplarla ilerler; uzun metin yoktur, nükte vardır. Şenlikler: ilkbahar Buz Çözülümü (Akar), yaz Uçurtma Günü (Esin), sonbahar Hasat Davulu (Balkaya), kış Kor Gecesi (Kor).

## Görünüm

Hedef `art/raw/target-*.png`: elle boyanmış eski bir gezi tomarı gibi. Mitik, eski bir Asya; kat kat sisli dağlar, sakin ve doğal renkler, iki adımlı yumuşak gölge, kâğıt dokusu, gerçek ahşap ve taş işçiliği. Oyuncak ya da masal kulübesi değil (ayrıntı: `docs/MIMARI.md`). Pencere ve fenerler saf sıcak kehribar boyanır ki gece yansınlar. Arayüz kâğıt, ahşap ve bakır hissi verir, sade kalır: ekranda en çok bir ana panel, az yazı, büyük tıklama alanı. Dünya her zaman görünür.

**Seyir modu** (F): arayüz kaybolur, kamera ağır ağır gezer. Oyun arkada açık bırakmaya değer olmalı.

## Teknik hedef

Bu dizüstünde (Ryzen 5600H, tümleşik Vega, 14 GB bellek) 1920x1080 pencerede ortalama 40+ kare; bellek 3 GB altı; paket 1,5 GB altı. Dil Türkçe.
