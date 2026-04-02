# Dokumentasi OTA lewat BLE - Mesin Laundry IoT

## Apa itu OTA?

OTA (Over-The-Air) adalah cara mengupdate firmware ESP32 tanpa perlu kabel USB.
Pada sistem ini, update firmware dilakukan lewat **BLE** langsung dari aplikasi Android.

Tidak perlu WiFi sama sekali.

---

## UUID yang Digunakan

| Characteristic | UUID | Arah |
|---|---|---|
| Write (perintah) | `...123456789abd` | App → ESP32 |
| Notify (status) | `...123456789abe` | ESP32 → App |
| OTA Data | `...123456789abf` | App → ESP32 |

OTA menggunakan **characteristic terpisah** (`OTA UUID`) agar tidak bentrok dengan perintah mesin biasa.

---

## Alur OTA Step by Step

### Langkah 1 — App kirim header start

Tulis ke **OTA UUID**:
```
ota_start|<ukuran_file_dalam_bytes>
```

Contoh untuk file 512.000 bytes:
```
ota_start|512000
```

ESP32 akan:
- Mencari partisi OTA yang tersedia di flash
- Membuka sesi tulis OTA
- Membalas lewat Notify: `ota_ok|start`

---

### Langkah 2 — App kirim data binary dalam chunks

Tulis ke **OTA UUID** berulang kali, masing-masing berisi potongan data binary file `.bin`.

- Ukuran chunk yang disarankan: **256 – 512 bytes** per paket
- Tidak perlu urutan khusus, kirim terus sampai habis
- ESP32 akan otomatis kirim progress lewat Notify setiap 10KB:

```
ota_prog|25     ← artinya 25% selesai
ota_prog|50
ota_prog|75
```

---

### Langkah 3 — App kirim perintah selesai

Tulis ke **OTA UUID**:
```
ota_end
```

ESP32 akan:
- Memverifikasi integritas firmware yang diterima
- Mengatur partisi baru sebagai boot partition
- Membalas lewat Notify: `ota_ok|done`
- Restart otomatis dalam 500ms

---

## Response dari ESP32 (lewat Notify UUID)

| Response | Arti |
|---|---|
| `ota_ok\|start` | Header diterima, siap terima data |
| `ota_prog\|<persen>` | Progress transfer (0-100) |
| `ota_ok\|done` | OTA selesai, ESP32 akan restart |
| `ota_err\|no_partition` | Tidak ada partisi OTA di flash |
| `ota_err\|begin_failed` | Gagal membuka sesi OTA |
| `ota_err\|write_failed` | Gagal menulis chunk ke flash |
| `ota_err\|verify_failed` | Firmware tidak valid setelah selesai |
| `ota_err\|set_boot_failed` | Gagal set partisi boot baru |

---

## Diagram Alur

```
App                              ESP32
 |                                |
 | -- ota_start|512000 -------->  |  (OTA UUID)
 |                                |  Cari partisi, buka sesi OTA
 | <-- ota_ok|start ------------  |  (Notify UUID)
 |                                |
 | -- [chunk 1: 512 bytes] ---->  |  (OTA UUID)
 | -- [chunk 2: 512 bytes] ---->  |
 | -- [chunk 3: 512 bytes] ---->  |
 | ...                            |
 | <-- ota_prog|10 -------------  |  (setiap 10KB)
 | <-- ota_prog|20 -------------  |
 | ...                            |
 | -- [chunk N: last bytes] --->  |
 |                                |
 | -- ota_end ----------------->  |  (OTA UUID)
 |                                |  Verifikasi firmware
 | <-- ota_ok|done -------------  |  (Notify UUID)
 |                                |  ESP32 restart dalam 500ms
```

---

## Yang Perlu Diperhatikan di Sisi App

### MTU (ukuran paket BLE)
ESP32 sudah dikonfigurasi untuk menerima MTU hingga **512 bytes**.
App Android perlu request MTU yang sama setelah connect:

```kotlin
// Contoh Android (Kotlin)
gatt.requestMtu(512)
```

Setelah MTU negotiation berhasil, baru mulai kirim OTA.

### Ukuran chunk
Gunakan ukuran chunk = **MTU - 3 bytes** (overhead BLE).
Jika MTU 512, gunakan chunk 509 bytes.

### File yang dikirim
File yang dikirim adalah file `.bin` hasil compile Arduino IDE.
Lokasi file biasanya di:
```
%TEMP%\arduino_build_XXXXXX\<nama_sketch>.ino.bin
```
Atau bisa di-export dari Arduino IDE: `Sketch → Export Compiled Binary`

### Jangan kirim OTA saat mesin sedang jalan
OTA akan menyebabkan ESP32 restart. Pastikan tidak ada transaksi aktif (stage bukan 3) sebelum mulai OTA.
Cek dulu dengan `stat_now` lewat Write UUID.

---

## Partisi Flash ESP32

ESP32 perlu dikonfigurasi dengan partition table yang mendukung OTA.
Gunakan partition scheme **"Minimal SPIFFS (1.9MB APP with OTA)"** di Arduino IDE:

```
Tools → Partition Scheme → Minimal SPIFFS (1.9MB APP with OTA)
```

Tanpa ini, OTA tidak akan bisa berjalan karena tidak ada partisi OTA di flash.
