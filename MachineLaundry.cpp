#include "MachineLaundry.h"

// ========================= MACHINE CLASS ==========================

void Machine::Machine_Init(){
  Serial.begin(115200);
  pinMode(LED_STATUS_WIFI, OUTPUT);
  pinMode(PIN_ACTIVE_MACHINE, OUTPUT);
  pinMode(BTN_BYPASS, INPUT);
  digitalWrite(PIN_ACTIVE_MACHINE, LOW);
  delay(100);
  BtnLastState = HIGH;
}

void Machine::Machine_EraseEEPROM(){
  if(!EEPROM.begin(EE_SIZE)){
    delay(5000);
    ESP.restart();
  }
  for(uint8_t b = 0; b < EE_SIZE; b++) EEPROM.write(b, 0);
  EEPROM.commit();
}

void Machine::Machine_InitReadEEPROM(){
  if(!EEPROM.begin(EE_SIZE)){
    delay(5000);
    ESP.restart();
  }
  eeMachineStatus = EEPROM.read(EE_ADDR_STATUS);
  eeMachineTimeOn = EEPROM.read(EE_ADDR_TIME_ON);
  eeMachineState  = EEPROM.read(EE_ADDR_STAGE);
  eeByPass        = EEPROM.read(EE_ADDR_BYPASS);

  uint8_t id_len = EEPROM.read(EE_ADDR_ID_LEN);
  if(id_len > 0 && id_len <= 24){
    char myID[25] = {0};
    for(uint8_t a = 0; a < id_len; a++) myID[a] = EEPROM.read(EE_ADDR_ID_TRAN + a);
    _idTransaction = String(myID);
  }
}

void Machine::Machine_WriteIdEEPROM(){
  uint8_t id_len = (uint8_t)min((int)_idTransaction.length(), 24);
  EEPROM.write(EE_ADDR_ID_LEN, id_len);
  for(uint8_t a = 0; a < id_len; a++) EEPROM.write(EE_ADDR_ID_TRAN + a, _idTransaction[a]);
  EEPROM.commit();
}

void Machine::Machine_printEEPROM(bool debug){
  if(debug){
    Serial.println("=== EEPROM ===");
    Serial.print("Status  : "); Serial.println(eeMachineStatus);
    Serial.print("Menit   : "); Serial.println(eeMachineTimeOn);
    Serial.print("Stage   : "); Serial.println(eeMachineState);
    Serial.print("Bypass  : "); Serial.println(eeByPass);
    Serial.print("ID Tran : "); Serial.println(_idTransaction);
  }
}

void Machine::Machine_UpdateEEPROM(){
  EEPROM.write(EE_ADDR_STATUS, 0);
  EEPROM.write(EE_ADDR_TIME_ON, 0);
  EEPROM.write(EE_ADDR_STAGE, 1);
  EEPROM.write(EE_ADDR_ID_LEN, 0);
  EEPROM.commit();
  eeMachineState = 1;
  _idTransaction = "";
}

void Machine::Machine_TriggerON(){
  if(machineTrigger){
    for(uint8_t aa = 0; aa < 3; aa++){
      digitalWrite(PIN_ACTIVE_MACHINE, HIGH);
      delay(50);
      digitalWrite(PIN_ACTIVE_MACHINE, LOW);
      delay(2000);
    }
    machineTrigger = false;
  }
}

void Machine::Machine_TimerRunning(){
  Machine::Machine_ButtonByPass();

  if(forceFinish){
    MachineRunning = false;
    machineTrigger = false;
    serverUpdate   = true;
    prevTime       = 0;
    forceFinish    = false;
  }

  if(MachineRunning){
    EEPROM.write(EE_ADDR_STAGE, 3);
    EEPROM.commit();

    if((millis() - prevTime) >= 2000){
      detik++;
      if(detik == 30){
        menit++;
        detik = 0;
      }

      if(menit == eeMachineTimeOn){
        EEPROM.write(EE_ADDR_STAGE, 4);
        EEPROM.commit();

        MachineRunning = false;
        serverUpdate   = true;
        menit          = 0;
      }

      prevTime = millis();
    }
  }
}

void Machine::Machine_BlinkLed(uint16_t d){
  digitalWrite(LED_STATUS_WIFI, LOW);  delay(d);
  digitalWrite(LED_STATUS_WIFI, HIGH); delay(d);
  digitalWrite(LED_STATUS_WIFI, LOW);  delay(d);
  digitalWrite(LED_STATUS_WIFI, HIGH); delay(d);
}

void Machine::Machine_ButtonByPass(){
  BtnCurrentState = digitalRead(BTN_BYPASS);

  if((BtnLastState == HIGH) && (BtnCurrentState == LOW)){
    BtnPressTime = millis();
  }
  else if((BtnLastState == LOW) && (BtnCurrentState == HIGH)){
    BtnRilisTime = millis();
    unsigned long held = BtnRilisTime - BtnPressTime;

    if(held > 3000 && held < 5500){
      Machine::Machine_BlinkLed(100);
      if(IsTransaction) forceFinish = true;
      else{
        Machine::Machine_UpdateEEPROM();
        delay(2000);
        ESP.restart();
      }
    }

    if(held > 9000 && held < 14000){
      Serial.println("BUTTON BYPASS DETECT");
      Machine::Machine_BlinkLed(100);
      eeByPass++;
      EEPROM.write(EE_ADDR_BYPASS, eeByPass);
      EEPROM.commit();
      machineTrigger = true;
      Machine::Machine_TriggerON();
    }
  }

  BtnLastState = BtnCurrentState;
}

// ========================= BLE CLASS ==========================

// Callback untuk Write characteristic (perintah dari app)
class BLEWriteCallback: public BLECharacteristicCallbacks {
  public:
    BLEWriteCallback(EspBLE* ble) : _ble(ble) {}

    void onWrite(BLECharacteristic* pChar) override {
      String val = pChar->getValue().c_str();
      val.trim();
      Serial.println("BLE Write: " + val);

      if(val == "stat_now"){ _ble->_broadcastReq = true; return; }
      if(val == "clear")   { _ble->_clearReq     = true; return; }
      if(val == "version") { _ble->_versionReq   = true; return; }

      // ON command: <no_machine>|<durasi>|<id_transaksi>
      int sep1 = val.indexOf('|');
      int sep2 = val.indexOf('|', sep1 + 1);

      if(sep1 != -1 && sep2 != -1){
        _ble->_btMachine       = val.substring(0, sep1).toInt();
        _ble->_btDuration      = val.substring(sep1 + 1, sep2).toInt();
        _ble->_btIdTransaction = val.substring(sep2 + 1);
        _ble->_btIdTransaction.trim();
        _ble->_commandReady    = true;

        Serial.printf("BLE ON => m:%d, t:%d, i:%s\n",
          _ble->_btMachine, _ble->_btDuration, _ble->_btIdTransaction.c_str());
      }
    }
  private:
    EspBLE* _ble;
};

// Callback untuk OTA characteristic (data binary dari app)
class BLEOtaCallback: public BLECharacteristicCallbacks {
  public:
    BLEOtaCallback(EspBLE* ble) : _ble(ble) {}

    void onWrite(BLECharacteristic* pChar) override {
      String val = pChar->getValue();
      val.trim();
      // Cek apakah ini header "ota_start|<size>"
      if(val.startsWith("ota_start|")){
        String header = String(val.c_str());
        _ble->_otaFileSize  = header.substring(10).toInt();
        _ble->_otaReceived  = 0;
        _ble->_otaPartition = esp_ota_get_next_update_partition(NULL);

        if(_ble->_otaPartition == nullptr){
          Serial.println("OTA: No OTA partition found!");
          _ble->_otaNotify("ota_err|no_partition");
          return;
        }

        esp_err_t err = esp_ota_begin(_ble->_otaPartition, _ble->_otaFileSize, &_ble->_otaHandle);
        if(err != ESP_OK){
          Serial.printf("OTA begin failed: %d\n", err);
          _ble->_otaNotify("ota_err|begin_failed");
          return;
        }

        _ble->_otaInProgress = true;
        Serial.printf("OTA start: %d bytes\n", _ble->_otaFileSize);
        _ble->_otaNotify("ota_ok|start");
        return;
      }

      // Cek apakah ini perintah selesai "ota_end"
      if(val == "ota_end" || val.startsWith("ota_end")){
        esp_err_t err = esp_ota_end(_ble->_otaHandle);
        if(err != ESP_OK){
          Serial.printf("OTA end failed: %d\n", err);
          _ble->_otaNotify("ota_err|verify_failed");
          _ble->_otaInProgress = false;
          return;
        }

        err = esp_ota_set_boot_partition(_ble->_otaPartition);
        if(err != ESP_OK){
          Serial.printf("OTA set boot failed: %d\n", err);
          _ble->_otaNotify("ota_err|set_boot_failed");
          _ble->_otaInProgress = false;
          return;
        }

        Serial.println("OTA success! Restarting...");
        _ble->_otaNotify("ota_ok|done");
        delay(500);
        ESP.restart();
        return;
      }

      // Data binary chunk
      if(_ble->_otaInProgress){
        // Gunakan std::string untuk hindari truncation pada null byte
        std::string raw = pChar->getValue().c_str();
        // Ambil raw value langsung dari characteristic untuk data binary
        uint8_t* data = pChar->getData();
        size_t   len  = pChar->getLength();

        esp_err_t err = esp_ota_write(_ble->_otaHandle, (const void*)data, len);
        if(err != ESP_OK){
          Serial.printf("OTA write failed: %d\n", err);
          _ble->_otaNotify("ota_err|write_failed");
          _ble->_otaInProgress = false;
          return;
        }

        _ble->_otaReceived += len;

        // Kirim progress setiap 10KB
        if((_ble->_otaReceived % 10240) < (uint32_t)len){
          uint8_t pct = (_ble->_otaFileSize > 0)
                        ? (uint8_t)((_ble->_otaReceived * 100) / _ble->_otaFileSize)
                        : 0;
          _ble->_otaNotify("ota_prog|" + String(pct));
        }
      }
    }
  private:
    EspBLE* _ble;
};

void EspBLE::_otaNotify(String msg){
  if(_pCharNotify){
    _pCharNotify->setValue(msg.c_str());
    _pCharNotify->notify();
  }
}

void EspBLE::onConnect(BLEServer* pServer){
  _clientConnected = true;
  Serial.println("BLE Client connected");
}

void EspBLE::onDisconnect(BLEServer* pServer){
  _clientConnected = false;
  Serial.println("BLE Client disconnected");
  BLEDevice::startAdvertising();
}

void EspBLE::BLE_Begin(String deviceName){
  BLEDevice::init(deviceName.c_str());
  BLEDevice::setMTU(512);

  _pServer = BLEDevice::createServer();
  _pServer->setCallbacks(this);

  BLEService* pService = _pServer->createService(BLEUUID(BLE_SERVICE_UUID), 20);

  // Write: perintah dari app (ON, stat_now, clear)
  _pCharWrite = pService->createCharacteristic(
    BLE_CHAR_WRITE_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  _pCharWrite->setCallbacks(new BLEWriteCallback(this));

  // Notify: status & response ke app
  _pCharNotify = pService->createCharacteristic(
    BLE_CHAR_NOTIFY_UUID,
    BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ
  );
  _pCharNotify->addDescriptor(new BLE2902());

  // OTA: terima data binary firmware
  _pCharOta = pService->createCharacteristic(
    BLE_CHAR_OTA_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  _pCharOta->setCallbacks(new BLEOtaCallback(this));

  pService->start();

  BLEAdvertising* pAdv = BLEDevice::getAdvertising();
  pAdv->addServiceUUID(BLE_SERVICE_UUID);
  pAdv->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.println("BLE started: " + deviceName);
}

void EspBLE::BLE_Stop(){
  BLEDevice::stopAdvertising();
  if(_pServer) _pServer->disconnect(0);
  Serial.println("BLE stopped");
}

bool EspBLE::BLE_CheckOnCommand(){
  if(!_commandReady) return false;
  _commandReady = false;

  if(_btMachine > 0 && _btDuration > 0){
    delay(500);
    String id8 = _btIdTransaction.length() >= 8 ? _btIdTransaction.substring(0, 8) : _btIdTransaction;
    String feedback = "2|" + id8;  // stage=2: transaksi diterima
    _pCharNotify->setValue(feedback.c_str());
    _pCharNotify->notify();
    Serial.println("BLE Callback ON: " + feedback);
    return true;
  }
  return false;
}

void EspBLE::BLE_SendVersion(){
  if(!_pCharNotify) return;
  delay(500);
  String msg = String(FIRMWARE_VERSION);
  _pCharNotify->setValue(msg.c_str());
  _pCharNotify->notify();
  Serial.println("BLE Version: " + msg);
}

void EspBLE::BLE_BroadcastStatus(uint8_t stage, String idTransaction){
  if(!_pCharNotify) return;
  delay(500);
  String id8 = idTransaction.length() >= 8 ? idTransaction.substring(0, 8) : idTransaction;
  if(id8.length() == 0) id8 = "-";
  String msg = String(stage) + "|" + id8;
  _pCharNotify->setValue(msg.c_str());
  _pCharNotify->notify();
  Serial.println("BLE Broadcast: " + msg);
}
