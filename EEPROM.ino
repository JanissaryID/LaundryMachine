void EEPROM_Init(){
  LaundryMachine.Machine_InitReadEEPROM();
  LaundryMachine.Machine_printEEPROM(DEBUG);
  LaundryMachine.setMachineTrigger(true);

  uint8_t state = LaundryMachine.getEeMachineState();
  Serial.print("STATE : "); Serial.println(state);

  if(state == 0 || state == 1){
    LaundryMachine.setState(BT_STATE);
  }
  else if(state >= 2 && state <= 4){
    LaundryMachine.setState(WIFI_STATE);
    updateState = true;
  }

  if(LaundryMachine.getEeMachineStatus()){
    if(state == 3){
      Serial.println("Lanjut counter, setelah restart");
      LaundryMachine.setMachineTrigger(false);
      LaundryMachine.setMachineRunning(true);
      LaundryMachine.setIsTransaction(true);
    }
    else if(state == 4){
      Serial.println("Lanjut selesai, setelah restart");
      LaundryMachine.setMachineTrigger(false);
      LaundryMachine.setMachineRunning(false);
      LaundryMachine.setIsTransaction(true);
      LaundryMachine.setServerUpdate(true);
    }
  }
}

// Jalankan sekali saat pertama kali upload ke mesin baru
// Ganti EEPROM_Init() dengan EEPROM_FirstInit() di void setup()
void EEPROM_FirstInit(){
  Serial.begin(115200);

  // STEP 1 — Hapus EEPROM (jalankan sekali, lalu comment)
//   LaundryMachine.Machine_EraseEEPROM();

  // Verifikasi — pastikan EEPROM kosong / terbaca dengan benar
  LaundryMachine.Machine_InitReadEEPROM();
  LaundryMachine.Machine_printEEPROM(DEBUG);
}
