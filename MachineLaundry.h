#ifndef MachineLaundry_h
#define MachineLaundry_h

#include <string>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "EEPROM.h"

// BLE UUIDs
#define BLE_SERVICE_UUID      "12345678-1234-1234-1234-123456789abc"
#define BLE_CHAR_WRITE_UUID   "12345678-1234-1234-1234-123456789abd"  // App -> ESP (command)
#define BLE_CHAR_NOTIFY_UUID  "12345678-1234-1234-1234-123456789abe"  // ESP -> App (status)
#define BLE_CHAR_OTA_UUID     "12345678-1234-1234-1234-123456789abf"  // App -> ESP (OTA data)

#define FIRMWARE_VERSION "v2.0"

// ID untuk setup awal mesin sudah tidak diperlukan

// EEPROM Layout (total 30 byte)
// Addr 0        : status mesin (0/1)
// Addr 1        : durasi menit
// Addr 2        : stage (0-4)
// Addr 3        : counter bypass
// Addr 4        : panjang id transaksi
// Addr 5 - 29  : id transaksi (maks 24 char)
#define EE_ADDR_STATUS    0
#define EE_ADDR_TIME_ON   1
#define EE_ADDR_STAGE     2
#define EE_ADDR_BYPASS    3
#define EE_ADDR_ID_LEN    4
#define EE_ADDR_ID_TRAN   5
#define EE_SIZE           30

// GPIO Pin
#define LED_STATUS_WIFI     19
#define BTN_BYPASS          34
#define PIN_ACTIVE_MACHINE  25

#define STATE_WAITING   0
#define STATE_RUNNING   1
#define STATE_FINISH    2

#define T_ON_MACHINE    4

#define BT_STATE      1
#define WIFI_STATE    2

class Machine {
  public:
    void Machine_Init();
    void Machine_BlinkLed(uint16_t d);

    void Machine_EraseEEPROM();
    void Machine_UpdateEEPROM();
    void Machine_WriteIdEEPROM();
    void Machine_InitReadEEPROM();

    void Machine_TriggerON();
    void Machine_TimerRunning();
    void Machine_ButtonByPass();
    void Machine_printEEPROM(bool debug);

    String getIdTransaction()const         { return _idTransaction; }
    void   setIdTransaction(String idTran) { _idTransaction = idTran; }

    uint8_t getEeMachineStatus()const { return eeMachineStatus; }
    uint8_t getEeMachineState()const  { return eeMachineState; }

    bool getMachineTrigger()const        { return machineTrigger; }
    void setMachineTrigger(bool trigger) { machineTrigger = trigger; }

    bool getServerUpdate()const       { return serverUpdate; }
    void setServerUpdate(bool server) { serverUpdate = server; }

    bool getMachineRunning()const       { return MachineRunning; }
    void setMachineRunning(bool status) { MachineRunning = status; }

    bool getIsTransaction()const       { return IsTransaction; }
    void setIsTransaction(bool status) { IsTransaction = status; }

    uint8_t getDetik()const          { return detik; }
    void    setDetik(uint8_t sDetik) { detik = sDetik; }

    uint8_t getMenit()const          { return menit; }
    void    setMenit(uint8_t sMenit) { menit = sMenit; }

    uint8_t getState()const          { return State; }
    void    setState(uint8_t sState) { State = sState; }

  private:
    String  _idTransaction  = "";

    bool    MachineRunning  = false;
    bool    IsTransaction   = false;
    bool    machineTrigger  = false;
    bool    forceFinish     = false;
    bool    serverUpdate    = false;
    uint8_t State           = 0;

    uint8_t       BtnCurrentState = 0;
    uint8_t       BtnLastState    = 0;
    unsigned long BtnPressTime    = 0;
    unsigned long BtnRilisTime    = 0;

    uint8_t eeMachineStatus  = 0;
    uint8_t eeMachineTimeOn  = 0;
    uint8_t eeMachineState   = 0;
    uint8_t eeByPass         = 0;

    unsigned long prevTime = 0;
    uint8_t detik = 0;
    uint8_t menit = 0;
};

class EspBLE: public BLEServerCallbacks {
  public:
    void BLE_Begin(String deviceName);
    void BLE_Stop();

    // Mode 1: cek apakah ada perintah ON masuk dari app
    bool BLE_CheckOnCommand();

    // Cek apakah ada broadcast request "stat_now" dari app
    bool isBroadcastRequest(){
      if(_broadcastReq){
        _broadcastReq = false;
        return true;
      }
      return false;
    }

    // Cek apakah ada perintah clear dari app
    bool isClearRequest(){
      if(_clearReq){
        _clearReq = false;
        return true;
      }
      return false;
    }

    bool isVersionRequest(){
      if(_versionReq){
        _versionReq = false;
        return true;
      }
      return false;
    }

    uint8_t getBtMachine()const       { return _btMachine; }
    uint8_t getBtDuration()const      { return _btDuration; }
    String  getBtIdTransaction()const { return _btIdTransaction; }

    // Mode 2: broadcast status ringkas ke app  format: <stage>|<id_8char>
    void BLE_BroadcastStatus(uint8_t stage, String idTransaction);

    // Kirim versi firmware ke app
    void BLE_SendVersion();

    // OTA
    bool isOtaInProgress()const { return _otaInProgress; }

    // internal — dipanggil oleh BLEOtaCallback
    void _otaNotify(String msg);

    // BLEServerCallbacks
    void onConnect(BLEServer* pServer) override;
    void onDisconnect(BLEServer* pServer) override;

    friend class BLEWriteCallback;
    friend class BLEOtaCallback;

  private:
    void _parseData(String data);

    BLEServer*          _pServer        = nullptr;
    BLECharacteristic*  _pCharWrite     = nullptr;
    BLECharacteristic*  _pCharNotify    = nullptr;
    BLECharacteristic*  _pCharOta       = nullptr;

    String   _btBuffer;
    uint8_t  _btMachine       = 0;
    uint8_t  _btDuration      = 0;
    String   _btIdTransaction = "";

    bool     _commandReady    = false;
    bool     _broadcastReq    = false;
    bool     _clearReq        = false;
    bool     _versionReq      = false;
    bool     _clientConnected = false;

    // OTA state
    bool                    _otaInProgress  = false;
    size_t                  _otaFileSize    = 0;
    size_t                  _otaReceived    = 0;
    esp_ota_handle_t        _otaHandle      = 0;
    const esp_partition_t*  _otaPartition   = nullptr;
};

#endif
