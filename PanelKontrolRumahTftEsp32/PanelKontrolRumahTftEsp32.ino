// PanelKontrolRumahTftEsp32 — Panel kontrol rumah layar sentuh TFT dengan ESP32
// ESP32 + layar TFT ILI9341 2,4 inci (320x240) + sensor sentuh XPT2046
// + modul relay 2 channel (aktif LOW)
// ---------------------------------------------------------------------------
// Satu layar sentuh kecil jadi panel kontrol seluruh rumah: layar menampilkan
// dua tombol besar, LAMPU dan KIPAS. Sentuh tombolnya, relay yang sesuai
// menyala atau mati, dan status di layar langsung berubah. Tidak perlu lagi
// bangun dari sofa untuk menyalakan atau mematikan alat rumah.
//
// Layar dipakai mode landscape (rotasi 1, 320 lebar x 240 tinggi):
//   bar judul di atas, dua tombol besar di tengah, bar status di bawah.
// Tombol LAMPU di kiri, tombol KIPAS di kanan. Tombol yang sedang NYALA
// digambar hijau, yang MATI digambar abu-abu, supaya statusnya langsung
// terbaca dari jauh.
//
// Wiring (lihat schematic.png):
//   TFT ILI9341  CS  -> GPIO5,  DC -> GPIO2, RST -> GPIO4,
//                    MOSI -> GPIO23, SCK -> GPIO18 (bus SPI VSPI)
//   XPT2046      T_CS -> GPIO33, T_IRQ -> GPIO32,
//                    berbagi MOSI / MISO (GPIO19) / SCK dengan TFT
//   TFT + touch  VCC -> 3V3, LED -> 3V3, GND -> GND
//   Relay 1 (lampu)  IN1 -> GPIO26, VCC -> 5V, GND -> GND
//   Relay 2 (kipas)  IN2 -> GPIO27, VCC -> 5V, GND -> GND
//   Beban: lampu 220 V ke terminal NO relay 1, kipas 220 V ke NO relay 2.
//   COM tiap relay ke kabel fasa PLN.
//   PERHATIAN: jangan sentuh terminal 220 V saat alat menyala. Modul relay
//   harus yang ber-optocoupler dan terpisah dari sisi tegangan rendah.
//   ESP32 dicatu USB 5V; relay dicatu 5V dari pin VIN ESP32 (bukan 3V3).
//
// Kalibrasi sentuh: tiap panel XPT2046 punya rentang mentah yang sedikit
// berbeda. Konstanta TS_MIN_X / TS_MAX_X / TS_MIN_Y / TS_MAX_Y di bawah ini
// adalah nilai awal yang umum. Kalau titik sentuhan meleset, lihat Serial
// Monitor (115200 baud): sketch mencetak koordinat mentah tiap sentuhan,
// lalu sesuaikan keempat konstanta itu sampai tombolnya tepat disentuh.
//
// Library yang dipakai:
//   Adafruit GFX Library, Adafruit ILI9341, XPT2046_Touchscreen
//   (semuanya sudah terinstal; lihat folder libraries/ di repo ini)
// ---------------------------------------------------------------------------

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

// ------------------------- Konfigurasi pin ---------------------------------
// Pin layar TFT ILI9341 (bus SPI VSPI ESP32).
constexpr uint8_t PIN_TFT_CS  = 5;
constexpr uint8_t PIN_TFT_DC  = 2;
constexpr uint8_t PIN_TFT_RST = 4;

// Pin sensor sentuh XPT2046 (berbagi bus SPI dengan TFT).
// GPIO33 / GPIO32 dipilih supaya tidak memakai pin strapping boot ESP32.
constexpr uint8_t PIN_TOUCH_CS  = 33;
constexpr uint8_t PIN_TOUCH_IRQ = 32;

// Pin kontrol relay (modul relay aktif LOW: LOW = relay ON).
constexpr uint8_t PIN_RELAY_LAMPU = 26;
constexpr uint8_t PIN_RELAY_KIPAS = 27;

// Logika relay aktif LOW.
constexpr uint8_t RELAY_NYALA = LOW;
constexpr uint8_t RELAY_MATI  = HIGH;

// ------------------------- Layar (320 x 240, landscape) --------------------
constexpr uint16_t LEBAR_LAYAR  = 320;
constexpr uint16_t TINGGI_LAYAR = 240;
constexpr uint8_t  ROTASI_LAYAR = 1;  // landscape

// ------------------------- Kalibrasi sentuh --------------------------------
// Rentang mentah XPT2046 (nilai awal yang umum; sesuaikan bila meleset).
constexpr int16_t TS_MIN_X = 300;
constexpr int16_t TS_MAX_X = 3800;
constexpr int16_t TS_MIN_Y = 300;
constexpr int16_t TS_MAX_Y = 3800;

// Tekanan sentuh minimum supaya sentuhan ringan tidak dihitung.
constexpr uint16_t TEKANAN_MINIMUM = 10;

// ------------------------- Tata letak tombol di layar -----------------------
constexpr int16_t TOMBOL_LEBAR   = 130;
constexpr int16_t TOMBOL_TINGGI  = 80;
constexpr int16_t TOMBOL_Y       = 60;
constexpr int16_t TOMBOL_LAMPU_X = 20;
constexpr int16_t TOMBOL_KIPAS_X = 170;
constexpr int16_t BAR_STATUS_Y   = 160;
constexpr int16_t BAR_STATUS_H   = 40;

// Jeda antar pembacaan sentuhan supaya satu sentuhan tidak dihitung dua kali.
constexpr unsigned long JEDA_SENTUH_MS = 300;

// ------------------------- Objek layar dan sentuh --------------------------
Adafruit_ILI9341 tft(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
XPT2046_Touchscreen sentuh(PIN_TOUCH_CS, PIN_TOUCH_IRQ);

// Status tiap alat (false = mati, true = nyala).
bool lampuNyala = false;
bool kipasNyala = false;

// Waktu sentuhan terakhir yang diproses (untuk debounce).
unsigned long waktuSentuhTerakhirMs = 0;

// ------------------------- Gambar layar ------------------------------------
void gambarJudul() {
  tft.fillRect(0, 0, LEBAR_LAYAR, 40, ILI9341_NAVY);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(20, 12);
  tft.print("PANEL RUMAH");
}

void gambarTombol(int16_t x, const char *label, bool nyala) {
  uint16_t warna = nyala ? ILI9341_GREEN : ILI9341_DARKGREY;
  tft.fillRoundRect(x, TOMBOL_Y, TOMBOL_LEBAR, TOMBOL_TINGGI, 10, warna);
  tft.drawRoundRect(x, TOMBOL_Y, TOMBOL_LEBAR, TOMBOL_TINGGI, 10, ILI9341_WHITE);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(3);
  tft.setCursor(x + 20, TOMBOL_Y + 12);
  tft.print(label);
  tft.setTextSize(2);
  tft.setCursor(x + 35, TOMBOL_Y + 48);
  tft.print(nyala ? "NYALA" : "MATI");
}

void gambarStatus() {
  tft.fillRect(0, BAR_STATUS_Y, LEBAR_LAYAR, BAR_STATUS_H, ILI9341_BLACK);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setTextSize(2);
  tft.setCursor(20, BAR_STATUS_Y + 12);
  tft.print("Lampu: ");
  tft.print(lampuNyala ? "NYALA" : "MATI");
  tft.print("  Kipas: ");
  tft.print(kipasNyala ? "NYALA" : "MATI");
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(20, BAR_STATUS_Y + BAR_STATUS_H + 8);
  tft.print("Sentuh tombol untuk ON/OFF");
}

void gambarLayarAwal() {
  tft.fillScreen(ILI9341_BLACK);
  gambarJudul();
  gambarTombol(TOMBOL_LAMPU_X, "LAMPU", lampuNyala);
  gambarTombol(TOMBOL_KIPAS_X, "KIPAS", kipasNyala);
  gambarStatus();
}

// Gambar ulang hanya tombol yang berubah supaya layar tidak berkedip.
void gambarUlangTombol() {
  gambarTombol(TOMBOL_LAMPU_X, "LAMPU", lampuNyala);
  gambarTombol(TOMBOL_KIPAS_X, "KIPAS", kipasNyala);
  gambarStatus();
}

// ------------------------- Relay -------------------------------------------
void aturRelay(uint8_t pinRelay, bool nyala, const char *nama) {
  digitalWrite(pinRelay, nyala ? RELAY_NYALA : RELAY_MATI);
  Serial.print(nama);
  Serial.println(nyala ? " NYALA" : " MATI");
}

void balikStatusLampu() {
  lampuNyala = !lampuNyala;
  aturRelay(PIN_RELAY_LAMPU, lampuNyala, "Lampu");
}

void balikStatusKipas() {
  kipasNyala = !kipasNyala;
  aturRelay(PIN_RELAY_KIPAS, kipasNyala, "Kipas");
}

// ------------------------- Sentuhan ----------------------------------------
// Ubah koordinat mentah XPT2046 menjadi koordinat piksel layar landscape.
void ubahKeKoordinatLayar(const TS_Point &titik, int16_t &px, int16_t &py) {
  px = map(titik.x, TS_MIN_X, TS_MAX_X, 0, LEBAR_LAYAR);
  py = map(titik.y, TS_MIN_Y, TS_MAX_Y, 0, TINGGI_LAYAR);
}

// Cek apakah sebuah titik layar berada di dalam tombol tertentu.
bool diDalamTombol(int16_t px, int16_t py, int16_t tombolX) {
  return px >= tombolX && px < tombolX + TOMBOL_LEBAR &&
         py >= TOMBOL_Y && py < TOMBOL_Y + TOMBOL_TINGGI;
}

// Baca satu sentuhan dan proses tombol yang disentuh.
// Mengembalikan true kalau ada tombol yang berhasil diproses.
bool prosesSentuhan() {
  if (!sentuh.touched()) {
    return false;
  }
  if (millis() - waktuSentuhTerakhirMs < JEDA_SENTUH_MS) {
    return false;
  }
  TS_Point titik = sentuh.getPoint();
  if (titik.z < TEKANAN_MINIMUM) {
    return false;
  }
  waktuSentuhTerakhirMs = millis();

  int16_t px = 0;
  int16_t py = 0;
  ubahKeKoordinatLayar(titik, px, py);
  Serial.print("Sentuh mentah x=");
  Serial.print(titik.x);
  Serial.print(" y=");
  Serial.print(titik.y);
  Serial.print(" -> layar x=");
  Serial.print(px);
  Serial.print(" y=");
  Serial.println(py);

  if (diDalamTombol(px, py, TOMBOL_LAMPU_X)) {
    balikStatusLampu();
    gambarUlangTombol();
    return true;
  }
  if (diDalamTombol(px, py, TOMBOL_KIPAS_X)) {
    balikStatusKipas();
    gambarUlangTombol();
    return true;
  }
  return false;
}

// ------------------------- Setup dan loop ----------------------------------
void setup() {
  Serial.begin(115200);
  Serial.println("Panel Kontrol Rumah TFT - mulai");

  pinMode(PIN_RELAY_LAMPU, OUTPUT);
  pinMode(PIN_RELAY_KIPAS, OUTPUT);
  digitalWrite(PIN_RELAY_LAMPU, RELAY_MATI);
  digitalWrite(PIN_RELAY_KIPAS, RELAY_MATI);

  tft.begin();
  tft.setRotation(ROTASI_LAYAR);
  sentuh.begin();
  sentuh.setRotation(ROTASI_LAYAR);

  gambarLayarAwal();
  Serial.println("Panel siap - sentuh LAMPU atau KIPAS");
}

void loop() {
  prosesSentuhan();
  delay(20);
}
