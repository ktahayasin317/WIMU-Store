# HİPERNOVA

C++17 ile yazılmış 3B neon hız oyunu. Uzayda bükülen, takla atan bir yolda ışık hızına yaklaşır, kristalleri parçalar, kombo yapar ve boss yenersin.

![Oyundan bir an](docs/oyun2.jpg)

Hazır model, doku ya da ses dosyası yoktur: gemi, şehirler, gökyüzü, müzik ve efektlerin hepsi kodla üretilir. Çıktı tek bir çalıştırılabilir dosyadır.

## Kontroller

| | Klavye | Oyun kolu | Dokunmatik (tarayıcı) |
| --- | --- | --- | --- |
| Yönlen | Oklar / A-D | Sol çubuk | Parmağını kaydır |
| Zıpla | Space / W / Yukarı | A | Yukarı kaydır |
| Atıl, kristal parçala | Shift / X / sol tık | X, B veya RT | Dokun |
| Duraklat | Esc / P | Start | |
| Müzik, tam ekran, FPS | M, F11, F3 | | |

## Nasıl oynanır

- **Sarı orbları** topla: orblar güvenli yolu gösterir, komboyu ve hiper göstergeni doldurur.
- **Kristaller, dronlar ve pembe plazma** atılınca parçalanır. **Kırmızı duvarlar** kırılmaz, kaç. **Lazerlerin** üstünden zıpla.
- Engelin dibinden geçersen **KIL PAYI** bonusu alırsın.
- Hiper dolunca **HİPER MOD** başlar: birkaç saniye yenilmezsin, her şey kırılır, puan ikiye katlanır.
- Her bölgenin sonunda **boss** var. Topladığın her orb ona ateş eder. Yenince üç kapıdan birini seçip güçlenirsin.
- Puanların seviyeni artırır, seviye yeni gemiler açar.

> Oyunda yoğun ışık parlamaları ve hızlı hareket vardır; ışığa duyarlı epilepsisi olanlar için uygun değildir.

## Derleme

CMake 3.16+ ve bir C++17 derleyicisi gerekir. raylib 5.5 otomatik indirilir.

```bash
cmake -S . -B build && cmake --build build -j
./build/hipernova
```

Ubuntu/Debian'da önce: `sudo apt install build-essential cmake libgl-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libasound2-dev`

Tarayıcı sürümü: `emcmake cmake -S . -B build-web -DPLATFORM=Web -DGRAPHICS=GRAPHICS_API_OPENGL_ES3 && cmake --build build-web`

## Testler

```bash
ctest --test-dir build --output-on-failure
```

Oyun mantığı ekrandan bağımsızdır. Testler yolun kopuksuz olduğunu, her engelin geçilebildiğini, otomatik pilotla uzun oyunların çökmediğini, kare hızının oyunu değiştirmediğini ve seslerin kırpılmadığını denetler.

Görsel denetim için: `./hipernova --state play --seed 5 --shots 5,10 --out .` o saniyelerin görüntüsünü kaydeder.

## Kod yapısı

| Dosya | Görev |
| --- | --- |
| `src/track.*` | Sonsuz, bükülen yolun geometrisi |
| `src/game.*` | Oyun kuralları, engel üretimi, boss, otomatik pilot |
| `src/synth.*` | Müzik ve efekt sentezleyici |
| `src/render.*`, `src/gfx.*`, `src/shaders.hpp` | Sahne, parçacıklar, HDR ışıma, son işlem |
| `src/hud.*` | Arayüz ve menüler |
| `src/main.cpp` | Pencere, girdi, kayıt, oyun durumları |

## Üçüncü taraf

[raylib](https://github.com/raysan5/raylib) (zlib), [Exo 2](https://github.com/googlefonts/Exo-2.0) ve Russo One fontları (SIL OFL). Lisans metinleri `assets/` klasöründedir.
