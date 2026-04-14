#include <Wire.h>

#define PMSA003I_ADDR 0x12

// Buffer za PMSA003I podatke (32 bajta)
uint8_t pmsa003i_buffer[32];

void calculateChecksum() {
  uint16_t sum = 0;
  
  // Saberi sve bajtove od index 0 do 29 (prvih 30 bajtova)
  for(int i = 0; i < 30; i++) {
    sum += pmsa003i_buffer[i];
  }
  
  // Postavi checksum (big-endian)
  pmsa003i_buffer[30] = (sum >> 8) & 0xFF;
  pmsa003i_buffer[31] = sum & 0xFF;
}

void updateSensorData(uint16_t pm10, uint16_t pm25, uint16_t pm100) {
  // Start bytes (kao UART protokol)
  pmsa003i_buffer[0] = 0x42;  // Start byte 1
  pmsa003i_buffer[1] = 0x4D;  // Start byte 2
  
  // Frame length = 28 (0x001C)
  pmsa003i_buffer[2] = 0x00;
  pmsa003i_buffer[3] = 0x1C;
  
  // PM standard concentrations (big-endian)
  pmsa003i_buffer[4] = (pm10 >> 8) & 0xFF;   // PM1.0 standard high byte
  pmsa003i_buffer[5] = pm10 & 0xFF;          // PM1.0 standard low byte
  
  pmsa003i_buffer[6] = (pm25 >> 8) & 0xFF;   // PM2.5 standard high byte
  pmsa003i_buffer[7] = pm25 & 0xFF;          // PM2.5 standard low byte
  
  pmsa003i_buffer[8] = (pm100 >> 8) & 0xFF;  // PM10 standard high byte
  pmsa003i_buffer[9] = pm100 & 0xFF;         // PM10 standard low byte
  
  // PM environmental concentrations (standard + 1)
  pmsa003i_buffer[10] = ((pm10 + 1) >> 8) & 0xFF;   // PM1.0 env high byte
  pmsa003i_buffer[11] = (pm10 + 1) & 0xFF;          // PM1.0 env low byte
  
  pmsa003i_buffer[12] = ((pm25 + 1) >> 8) & 0xFF;   // PM2.5 env high byte
  pmsa003i_buffer[13] = (pm25 + 1) & 0xFF;          // PM2.5 env low byte
  
  pmsa003i_buffer[14] = ((pm100 + 1) >> 8) & 0xFF;  // PM10 env high byte
  pmsa003i_buffer[15] = (pm100 + 1) & 0xFF;         // PM10 env low byte
  
  // Particle counts (fiksne vrednosti za sada)
  pmsa003i_buffer[16] = 0x0B;  // particles >0.3μm = 3000 (0x0BB8)
  pmsa003i_buffer[17] = 0xB8;
  
  pmsa003i_buffer[18] = 0x07;  // particles >0.5μm = 2000 (0x07D0)
  pmsa003i_buffer[19] = 0xD0;
  
  pmsa003i_buffer[20] = 0x03;  // particles >1.0μm = 1000 (0x03E8)
  pmsa003i_buffer[21] = 0xE8;
  
  pmsa003i_buffer[22] = 0x01;  // particles >2.5μm = 500 (0x01F4)
  pmsa003i_buffer[23] = 0xF4;
  
  pmsa003i_buffer[24] = 0x00;  // particles >5.0μm = 200 (0x00C8)
  pmsa003i_buffer[25] = 0xC8;
  
  pmsa003i_buffer[26] = 0x00;  // particles >10.0μm = 50 (0x0032)
  pmsa003i_buffer[27] = 0x32;
  
  // Unused (0)
  pmsa003i_buffer[28] = 0x00;
  pmsa003i_buffer[29] = 0x00;
  
  // Checksum će se postaviti u onRequest()
}

void onRequest() {
  // Ažuriraj checksum pre slanja
  calculateChecksum();
  
  // DEBUG ispis (opcionalno)
  Serial.print("Sending PM2.5: ");
  Serial.print((pmsa003i_buffer[6] << 8) | pmsa003i_buffer[7]);
  Serial.println(" μg/m³");
  
  // Pošalji sve 32 bajta
  Wire.write(pmsa003i_buffer, 32);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("ESP32-C3 PMSA003I Emulator - WORKING VERSION");
  Serial.println("============================================");
  
  // Inicijalizuj podatke sa početnim vrednostima
  updateSensorData(15, 35, 45);  // PM1.0=15, PM2.5=35, PM10=45
  
  // I2C inicijalizacija
  Wire.begin(PMSA003I_ADDR);
  Wire.onRequest(onRequest);
  
  Serial.println("I2C Slave @ 0x12 (Adafruit 32-byte format)");
  Serial.println("Ready for Meshtastic...");
}

void loop() {
  // Simuliraj promenu vrednosti svakih 10 sekundi
  static unsigned long lastUpdate = 0;
  if(millis() - lastUpdate > 10000) {
    lastUpdate = millis();
    
    // Generiši nove vrednosti
    uint16_t pm25 = 20 + random(0, 30);  // 20-50 μg/m³
    uint16_t pm10 = pm25 + 10 + random(0, 20);  // 30-80 μg/m³
    uint16_t pm1 = pm25 - 5 + random(0, 10);    // 15-55 μg/m³
    
    updateSensorData(pm1, pm25, pm10);
    
    Serial.print("Updated: PM1.0=");
    Serial.print(pm1);
    Serial.print(", PM2.5=");
    Serial.print(pm25);
    Serial.print(", PM10=");
    Serial.println(pm10);
  }
  
  delay(100);
}
