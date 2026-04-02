# Dokumentasi Firmware Mesin Laundry IoT

**Versi Firmware:** v1.4
**Author:** Witaradya Adhi Dharma
**Maintainer:** Ranu
**Platform:** ESP32

---

## Apa itu program ini?

Program ini adalah firmware untuk mesin laundry pintar berbasis ESP32.
Mesin dikendalikan sepenuhnya lewat **Bluetooth Low Energy (BLE)** dari aplikasi Android.
Semua data penting disimpan di **EEPROM** sehingga mesin aman meski tiba-tiba mati listrik.

---

## Struktur File

| File | Fungsi |
|---|---|
| `LaundryProgram_v5.ino` | File utama — setup awal dan menjalankan semua proses |
| `MachineLaundry.h` | Definisi class, nama pin GPIO, UUID BLE, dan alamat EEPROM |
| `MachineLaundry.cpp` | Implementasi semua fungsi |
| `EEPROM.ino` | Baca data dari EEPROM saat boot, termasuk recovery jika mati listrik |

---

## Alur Program Saat Pertama Nyala (Boot)

```
1. Inisialisasi hardware   → atur pin GPIO, mulai Serial
2. Baca EEPROM             → cek status terakhir sebelum mati
3. Jalankan 2 task paralel:
     - TaskBLE   (core 0)  → terima perintah dari app lewat BLE
     - TaskTimer (core 1)  → jalankan timer mesin
```

---

## Dua Task yang Berjalan Bersamaan

ESP32 punya 2 core prosesor. Program memanfaatkan ini untuk menjalankan 2 pekerjaan sekaligus tanpa saling mengganggu.

### TaskBLE — Core 0

Bertugas menerima dan memproses semua perintah dari aplikasi Android.

```
Saat state = BT_STATE (standby):
  ├── Aktifkan BLE dengan nama "BLE M KL<nomor_mesin>"
  ├── Tunggu perintah ON dari app
  └── Jika perintah ON diterima:
        ├── Simpan ID transaksi & durasi ke EEPROM
        ├── Trigger relay (mesin fisik nyala)
        └── Pindah ke RUNNING_STATE (timer mulai jalan)

Kapan saja (semua state):
  ├── Jika app kirim "stat_now" → balas status mesin sekarang
  └── Jika app kirim "clear"   → reset data, kembali ke standby
```

### TaskTimer — Core 1

Bertugas menghitung waktu mesin berjalan.

```
Saat mesin jalan:
  ├── Timer berjalan, increment tiap 2 detik
  ├── Saat timer habis → stage = 4, tandai selesai
  └── Kembali ke BT_STATE, siap transaksi berikutnya
```

---

## Tombol Bypass (Tombol Fisik di Mesin)

Tombol ini berguna untuk situasi darurat tanpa perlu aplikasi.

| Durasi Tekan | Yang Terjadi |
|---|---|
| 3 – 5 detik | Paksa selesaikan transaksi aktif. Jika tidak ada transaksi, restart ESP32. |
| 9 – 14 detik | Nyalakan mesin manual tanpa transaksi (bypass). Counter bypass +1 di EEPROM. |

---

## Proteksi Mati Listrik

Setiap perubahan penting langsung disimpan ke EEPROM. Saat ESP32 nyala kembali, program membaca EEPROM dan melanjutkan dari kondisi terakhir.

| Stage | Kondisi Saat Mati | Yang Dilakukan Saat Nyala Lagi |
|---|---|---|
| 0 atau 1 | Standby, belum ada transaksi | Kembali menunggu perintah BLE |
| 2 | Perintah ON diterima, mesin belum jalan | Lanjut ke mode timer |
| 3 | Mesin sedang berjalan | Timer diulang dari 0 — app bisa kirim ON ulang |
| 4 | Timer selesai | Tandai selesai, siap transaksi baru |

> Jika mati listrik saat stage 3, app bisa deteksi lewat `stat_now`
> dan kirim perintah ON ulang untuk melanjutkan.

---

## State Machine

```
         ┌──────────────────────────────────────┐
         │                                      │
         ▼                                      │
   [ BT_STATE ]                                 │
   Standby, BLE aktif & advertising             │
   Menunggu perintah ON dari app                │
         │                                      │
   App kirim: 1|4|<id_transaksi>                │
         │                                      │
         ▼                                      │
   Simpan ke EEPROM, trigger relay              │
         │                                      │
         ▼                                      │
   [ RUNNING_STATE ]                              │
   Timer berjalan                               │
         │                                      │
   Timer habis / Force Finish / Clear           │
         │                                      │
   Stage = 4, reset state                       │
         │                                      │
         └──────────────────────────────────────┘
```

---

## Konstanta Penting

| Nama | Nilai | Keterangan |
|---|---|---|
| `FIRMWARE_VERSION` | `"v1.4"` | Versi firmware saat ini |
| `T_ON_MACHINE` | `4` | Durasi default mesin menyala (menit) jika app tidak kirim durasi |
| `LED_STATUS_WIFI` | GPIO 19 | LED indikator |
| `BTN_BYPASS` | GPIO 34 | Tombol bypass fisik |
| `PIN_ACTIVE_MACHINE` | GPIO 25 | Output ke relay mesin |

---

## Dokumentasi Lanjutan

| File | Isi |
|---|---|
| `DOKUMENTASI_BLE.md` | Protokol BLE lengkap — format perintah, response, tabel stage, contoh alur |
| `DOKUMENTASI_OTA.md` | Cara update firmware lewat BLE — alur, format data, panduan untuk developer app |

---

## Cara Upload Program (Pertama Kali ke Mesin Baru)

> Sebelum upload, pastikan partition scheme di Arduino IDE diset ke:
> `Tools → Partition Scheme → Minimal SPIFFS (1.9MB APP with OTA)`
> Ini wajib agar fitur OTA lewat BLE bisa berjalan.

1. Comment semua isi `void setup()` dan `void loop()`
2. Di `EEPROM.ino`, aktifkan `Machine_EraseEEPROM()`, comment yang lain
3. Upload → EEPROM terhapus bersih
4. Aktifkan `Machine_IdMachineEEPROM()`, isi sesuai store, ID mesin, dan nomor mesin
5. Upload → identitas mesin tersimpan ke EEPROM
6. Comment kembali `Machine_EraseEEPROM()` dan `Machine_IdMachineEEPROM()`
7. Uncomment semua isi `void setup()` dan `void loop()`
8. Upload program final → mesin siap digunakan
