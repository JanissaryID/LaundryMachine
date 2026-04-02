# Dokumentasi BLE - Mesin Laundry IoT

## Apa itu BLE di sini?

BLE (Bluetooth Low Energy) adalah satu-satunya cara komunikasi antara **aplikasi Android** dan **ESP32 di mesin laundry**. Tidak ada WiFi sama sekali.

- App mengirim perintah ke ESP32 lewat **Write**
- ESP32 membalas status ke app lewat **Notify**

---

## Identitas BLE Mesin

| | Nilai |
|---|---|
| Nama device | Diset di `BLE_DEVICE_NAME` pada `LaundryProgram_v5.ino` |
| Contoh | `BLE M KL1`, `BLE M KL2`, dst |
| Service UUID | `12345678-1234-1234-1234-123456789abc` |
| Write UUID | `12345678-1234-1234-1234-123456789abd` |
| Notify UUID | `12345678-1234-1234-1234-123456789abe` |
| OTA UUID | `12345678-1234-1234-1234-123456789abf` |

> Write UUID = saluran app → ESP32
> Notify UUID = saluran ESP32 → app (app harus subscribe dulu)
> OTA UUID = saluran khusus transfer firmware (lihat DOKUMENTASI_OTA.md)

---

## Perintah dari App ke ESP32 (Write UUID)

### 1. Nyalakan Mesin

Format:
```
<no_mesin>|<durasi_menit>|<id_transaksi>
```

Contoh nyalakan mesin nomor 1 selama 4 menit:
```
1|4|6306db9d33fbd98fa4f9e11e
```

| Field | Keterangan |
|---|---|
| no_mesin | Nomor mesin (digunakan app untuk identifikasi, tidak disimpan di ESP32) |
| durasi_menit | Berapa menit mesin akan menyala |
| id_transaksi | ID transaksi penuh dari database (disimpan ke EEPROM untuk recovery) |

ESP32 akan:
- Menyimpan ID transaksi & durasi ke EEPROM
- Trigger relay (mesin fisik nyala)
- Membalas konfirmasi lewat Notify

---

### 2. Cek Status Mesin

```
stat_now
```

ESP32 membalas status mesin saat ini lewat Notify. Bisa dikirim kapan saja.

---

### 3. Cek Versi Firmware

```
version
```

ESP32 akan membalas versi firmware yang sedang berjalan lewat Notify.

Contoh balasan:
```
ver|v1.4
```

Gunakan ini sebelum OTA untuk memastikan apakah update diperlukan.

---

### 4. Reset / Clear

```
clear
```

ESP32 akan:
- Hapus ID transaksi dari EEPROM
- Reset stage ke 1 (standby)
- Kembali menunggu perintah baru

Gunakan ini saat transaksi perlu dibatalkan atau ada data yang stuck.

---

## Balasan dari ESP32 ke App (Notify UUID)

Format balasan status:
```
<stage>|<id_8char>
```

Format balasan versi:
```
ver|<versi>
```

| Bagian | Keterangan |
|---|---|
| `stage` | Status mesin saat ini (lihat tabel stage) |
| `id_8char` | 8 karakter pertama ID transaksi, atau `-` jika kosong |
| `ver` | Prefix untuk balasan versi firmware |
| `versi` | Versi firmware, contoh `v1.4` |

Contoh balasan status:
```
3|6306db9d
```

Contoh balasan versi:
```
ver|v1.4
```

---

## Tabel Stage

| Stage | Arti | Penjelasan |
|---|---|---|
| `0` | Baru / kosong | EEPROM baru dihapus, belum ada data |
| `1` | Standby | Mesin siap, menunggu perintah ON |
| `2` | Perintah diterima | ON command masuk, mesin akan segera jalan |
| `3` | Sedang berjalan | Timer aktif, mesin nyala |
| `4` | Selesai | Timer habis, transaksi selesai normal |

### Cara baca dari sisi app:

| Stage | Tindakan App |
|---|---|
| 1 | Mesin kosong, boleh kirim perintah ON |
| 2 atau 3 | Mesin sedang dipakai, jangan kirim ON lagi |
| 4 | Transaksi selesai, update status di server |
| 3 setelah restart | Mati listrik di tengah jalan — kirim ON ulang dengan ID transaksi yang sama |

---

## Contoh Alur Lengkap

### Skenario 1 — Nyalakan Mesin Normal

```
App                              ESP32
 |                                |
 | -- 1|4|6306db9d33fbd98... -->  |   App kirim perintah ON
 |                                |   ESP simpan ID & durasi ke EEPROM
 |                                |   (tunggu 500ms)
 | <-- 2|6306db9d ---------------  |   ESP balas: stage 2, transaksi diterima
 |                                |   Relay trigger → mesin fisik nyala
 |                                |   Timer 4 menit mulai berjalan...
```

---

### Skenario 2 — Cek Status saat Mesin Jalan

```
App                              ESP32
 |                                |
 | -- stat_now ---------------->  |
 |                                |   (tunggu 500ms)
 | <-- 3|6306db9d ---------------  |   Stage 3 = sedang berjalan
```

---

### Skenario 3 — Mesin Selesai

```
App                              ESP32
 |                                |
 | -- stat_now ---------------->  |
 | <-- 4|6306db9d ---------------  |   Stage 4 = timer habis, selesai normal
 |                                |
 | (app update status ke server)  |   App yang handle update ke database
```

---

### Skenario 4 — Mati Listrik saat Mesin Jalan

```
App                              ESP32 (baru restart)
 |                                |
 | -- stat_now ---------------->  |   App cek kondisi
 | <-- 3|6306db9d ---------------  |   Stage 3 = mati di tengah jalan
 |                                |   ID transaksi masih tersimpan di EEPROM
 |                                |
 | -- 1|4|6306db9d33fbd98... -->  |   App kirim ON ulang dengan ID yang sama
 | <-- 2|6306db9d ---------------  |   Mesin nyala kembali, timer mulai dari 0
```

> Timer diulang dari 0 karena nilai menit tidak tersimpan di EEPROM.
> ID transaksi tetap sama sehingga app bisa melanjutkan transaksi yang sama.

---

### Skenario 5 — Cek Versi Firmware

```
App                              ESP32
 |                                |
 | -- version ----------------->  |
 |                                |   (tunggu 500ms)
 | <-- ver|v1.4 ----------------  |   ESP balas versi firmware
 |                                |
 | (app bandingkan dengan versi   |
 |  terbaru di server, jika beda  |
 |  lanjut ke proses OTA)         |
```

---

### Skenario 6 — Batalkan Transaksi

```
App                              ESP32
 |                                |
 | -- clear ------------------>   |
 |                                |   Reset EEPROM: stage=1, id=""
 |                                |   Kembali standby
```

---

## Catatan untuk Developer App

- Subscribe ke Notify UUID sebelum mengirim perintah apapun
- Semua balasan ESP32 ada delay 500ms — ini by design, bukan bug
- Perintah ON hanya diproses saat stage 0 atau 1
- ID transaksi di balasan hanya 8 karakter pertama — gunakan untuk matching, bukan sebagai ID penuh
- `clear` aman dikirim kapan saja, termasuk saat mesin sedang jalan
- BLE selalu aktif dan advertising, tidak perlu tunggu kondisi tertentu untuk scan
- Nomor mesin tidak disimpan di ESP32 — app yang menyimpan mapping antara nama BLE device dan nomor mesin
