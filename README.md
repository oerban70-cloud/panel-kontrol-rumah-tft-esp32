# Panel Kontrol Rumah Layar Sentuh TFT — ESP32 + ILI9341 + XPT2046 + Relay

Satu layar sentuh kecil jadi panel kontrol untuk seluruh rumah: layar TFT
menampilkan dua tombol besar, LAMPU dan KIPAS. Sentuh tombolnya, relay yang
sesuai menyala atau mati, dan status di layar langsung berubah. Tidak perlu
lagi bangun dari sofa untuk menyalakan atau mematikan alat rumah.

Video: https://www.youtube.com/shorts/VzJeVPmeSDY

## Yang dibutuhkan

| Komponen | Keterangan |
| --- | --- |
| ESP32 DevKit | WiFi + Bluetooth, dicatu USB 5V |
| Layar TFT ILI9341 2,4 inci | 320x240, SPI, sudah termasuk sensor sentuh XPT2046 |
| Modul relay 2 channel | Aktif LOW, 10A 250V, optocoupler |
| Lampu 220V | Beban channel 1 |
| Kipas 220V | Beban channel 2 |
| Adaptor 5V 2A | Catu daya USB untuk ESP32 |

## Wiring

| TFT ILI9341 | ESP32 |
| --- | --- |
| CS | GPIO5 |
| DC | GPIO2 |
| RST | GPIO4 |
| MOSI | GPIO23 |
| MISO | GPIO19 |
| SCK | GPIO18 |
| VCC | 3V3 |
| LED | 3V3 |
| GND | GND |

| Sensor sentuh XPT2046 | ESP32 |
| --- | --- |
| T_CS | GPIO33 |
| T_IRQ | GPIO32 |
| MOSI / MISO / SCK | Berbagi bus SPI dengan TFT (GPIO23 / GPIO19 / GPIO18) |
| VCC | 3V3 |
| GND | GND |

| Modul relay | ESP32 |
| --- | --- |
| IN1 (lampu) | GPIO26 |
| IN2 (kipas) | GPIO27 |
| VCC | 5V (pin VIN) |
| GND | GND |

| Beban 220V | Relay |
| --- | --- |
| Lampu | Terminal NO1 |
| Kipas | Terminal NO2 |
| Fasa PLN | Terminal COM1 dan COM2 (digabung) |
| Netral PLN | Langsung ke lampu dan kipas |

Lihat `schematic.png` untuk skema lengkapnya.

> PERHATIAN: bagian 220V hanya lewat terminal NO/COM relay. Jangan sentuh
> terminal relay atau kabel PLN saat alat menyala. Pastikan modul relay yang
> dipakai ber-optocoupler dan sisi tegangan rendah terpisah dari sisi 220V.

## Cara kerja

Layar dipakai mode landscape (rotasi 1, 320 lebar x 240 tinggi): bar judul
di atas, dua tombol besar di tengah, bar status di bawah. Tombol yang sedang
NYALA digambar hijau, yang MATI digambar abu-abu, supaya statusnya langsung
terbaca dari jauh.

Setiap sentuhan dibaca sensor XPT2046 sebagai koordinat mentah (0 sampai
4095), lalu diubah menjadi koordinat piksel layar. Sketch memeriksa tombol
mana yang disentuh, membalik status relay-nya, dan menggambar ulang tombol
itu saja supaya layar tidak berkedip. Debounce 300 milidetik mencegah satu
sentuhan dihitung dua kali.

Pin T_CS dan T_IRQ sengaja dipasang di GPIO33 dan GPIO32 supaya tidak memakai
pin strapping boot ESP32.

## Kalibrasi sentuh

Tiap panel XPT2046 punya rentang mentah yang sedikit berbeda. Konstanta
`TS_MIN_X`, `TS_MAX_X`, `TS_MIN_Y`, `TS_MAX_Y` di sketch adalah nilai awal
yang umum (300 sampai 3800). Kalau titik sentuhan meleset, lihat Serial
Monitor (115200 baud): sketch mencetak koordinat mentah tiap sentuhan, lalu
sesuaikan keempat konstanta itu sampai tombolnya tepat disentuh.

## Konfigurasi

| Pengaturan | Nilai |
| --- | --- |
| Ukuran layar | 320 x 240, landscape (rotasi 1) |
| Tombol LAMPU | x 20, y 60, 130 x 80 piksel |
| Tombol KIPAS | x 170, y 60, 130 x 80 piksel |
| Debounce sentuhan | 300 ms |
| Tekanan sentuh minimum | 10 |
| Serial Monitor | 115200 baud |

## Hasil compile (terverifikasi)

- Board: ESP32 DevKit (`esp32:esp32:esp32`), ESP32 core 4.0.0
- Sketch: 334.149 byte (25%) dari 1.310.720 byte program storage
- RAM: 25.368 byte (7%) dari 327.680 byte dynamic memory
- Library: Adafruit GFX, Adafruit ILI9341, XPT2046_Touchscreen 1.4.0
  (lihat folder `libraries/`)

## Lisensi

MIT — lihat `LICENSE`.
