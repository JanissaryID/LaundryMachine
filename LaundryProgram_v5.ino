/*
 * Author     : Witaradya Adhi Dharma
 * Maintainer : Ranu
 *
 * ============================================================
 *  PENGATURAN ARDUINO IDE (wajib sebelum upload)
 * ============================================================
 *  Board           : ESP32 Dev Module
 *  CPU Frequency   : 240MHz
 *  Flash Mode      : QIO
 *  Flash Size      : 4MB (32Mb)
 *  Partition Scheme: Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)
 *  Upload Speed    : 921600
 *  Core Debug Level: None
 * ============================================================
 *
 *  CARA UPLOAD PERTAMA KALI KE MESIN BARU
 * ============================================================
 *
 *  TAHAP 1 — Hapus EEPROM
 *  -----------------------
 *  1. Di EEPROM.ino, pada fungsi EEPROM_FirstInit():
 *       - Uncomment: LaundryMachine.Machine_EraseEEPROM()
 *       - Comment semua baris lainnya
 *  2. Di void setup(), ganti EEPROM_Init() dengan EEPROM_FirstInit()
 *  3. Upload program
 *  4. Buka Serial Monitor (115200 baud), pastikan tidak ada error
 *
 *  TAHAP 2 — Upload Program Final
 *  --------------------------------
 *  1. Di EEPROM.ino, comment semua isi EEPROM_FirstInit()
 *  2. Di void setup(), kembalikan ke EEPROM_Init()
 *  3. Sesuaikan BLE_DEVICE_NAME di bawah dengan nama mesin
 *  4. Upload program
 *  5. Mesin siap digunakan
 *
 *  CATATAN:
 *  - Untuk update firmware selanjutnya, gunakan OTA lewat BLE
 *    (lihat DOKUMENTASI_OTA.md)
 *  - Jangan lupa sesuaikan program relay sebelum deploy ke mesin
 * ============================================================
 */

// Nama BLE mesin ini — sesuaikan sebelum upload
#define BLE_DEVICE_NAME "BLE M KL1"

#include "MachineLaundry.h"

#define DEBUG 1

TaskHandle_t Task1, Task2;

Machine LaundryMachine;
EspBLE  BTmachine;

bool updateState = false;

void setup(){
  LaundryMachine.Machine_Init();
  EEPROM_Init();

  xTaskCreatePinnedToCore(
    TaskBLE,   "TaskBLE",   10000, NULL, 1, &Task1, 0);
  delay(500);

  xTaskCreatePinnedToCore(
    TaskTimer, "TaskTimer", 10000, NULL, 1, &Task2, 1);
  delay(500);

  vTaskDelete(NULL);
}

void TaskBLE(void* pvParameters){
  while(1){
    if(LaundryMachine.getState() == BT_STATE){
      if(!updateState){
        BTmachine.BLE_Begin(BLE_DEVICE_NAME);
        EEPROM.write(EE_ADDR_STAGE, 1);
        EEPROM.commit();
        updateState = true;
      }

      // Perintah ON dari app
      if(BTmachine.BLE_CheckOnCommand()){
        uint8_t duration = BTmachine.getBtDuration() > 0 ? BTmachine.getBtDuration() : T_ON_MACHINE;

        LaundryMachine.setIdTransaction(BTmachine.getBtIdTransaction());
        LaundryMachine.Machine_WriteIdEEPROM();

        EEPROM.write(EE_ADDR_STATUS, 1);
        EEPROM.write(EE_ADDR_TIME_ON, duration);
        EEPROM.write(EE_ADDR_STAGE, 2);
        EEPROM.commit();

        LaundryMachine.setMenit(0);
        LaundryMachine.setDetik(0);
        LaundryMachine.setMachineTrigger(true);
        LaundryMachine.Machine_TriggerON();

        LaundryMachine.setMachineRunning(true);
        LaundryMachine.setIsTransaction(true);
        LaundryMachine.setState(WIFI_STATE);
      }
    }

    // Broadcast status (berlaku di semua state)
    if(BTmachine.isBroadcastRequest()){
      uint8_t stage  = LaundryMachine.getEeMachineState();
      String  idTran = LaundryMachine.getIdTransaction();
      BTmachine.BLE_BroadcastStatus(stage, idTran);
    }

    // Cek versi firmware
    if(BTmachine.isVersionRequest()){
      BTmachine.BLE_SendVersion();
    }

    // Clear: reset ke standby
    if(BTmachine.isClearRequest()){
      LaundryMachine.Machine_UpdateEEPROM();
      LaundryMachine.setIdTransaction("");
      LaundryMachine.setMachineRunning(false);
      LaundryMachine.setIsTransaction(false);
      LaundryMachine.setServerUpdate(false);
      updateState = false;
      LaundryMachine.setState(BT_STATE);
      Serial.println("BLE Clear: reset ke standby");
    }

    vTaskDelay(100);
  }
}

void TaskTimer(void* pvParameters){
  while(1){
    LaundryMachine.Machine_TimerRunning();

    // Timer selesai → tandai stage 4, kembali ke BT_STATE
    if(LaundryMachine.getServerUpdate()){
      LaundryMachine.setServerUpdate(false);
      LaundryMachine.setMachineRunning(false);
      LaundryMachine.setIsTransaction(false);
      LaundryMachine.Machine_UpdateEEPROM();
      LaundryMachine.setMenit(0);
      LaundryMachine.setDetik(0);
      LaundryMachine.setMachineTrigger(true);
      updateState = false;
      LaundryMachine.setState(BT_STATE);
      Serial.println("Timer selesai, kembali ke BT_STATE");
    }

    vTaskDelay(100);
  }
}

void loop(){}
