#include <Wire.h>
#include <HardwareSerial.h>

// ========== KONFIGURACIJA PINOVA ==========
const int PMS_RX_PIN = 20;    // Default RX pin za PMS9103M
const int PMS_TX_PIN = 21;    // Default TX pin za PMS9103M
const int SUSPEND_PIN = 1;    // GPIO1 za suspend/resume senzora

// ========== I2C KONFIGURACIJA ==========
#define PMSA003I_ADDR 0x12
uint8_t pmsa003i_buffer[32];

// ========== STRUKTURE PODATAKA ==========
struct PMSData {
  uint16_t pm1_0;
  uint16_t pm2_5;
  uint16_t pm10;
  uint16_t pm1_0_atmos;
  uint16_t pm2_5_atmos;
  uint16_t pm10_atmos;
  uint16_t particles_0_3;
  uint16_t particles_0_5;
  uint16_t particles_1_0;
  uint16_t particles_2_5;
  uint16_t particles_5_0;
  uint16_t particles_10;
};

struct MinuteAverage {
  float pm1_0_avg;
  float pm2_5_avg;
  float pm10_avg;
  float pm1_0_atmos_avg;
  float pm2_5_atmos_avg;
  float pm10_atmos_avg;
  float particles_0_3_avg;
  float particles_0_5_avg;
  float particles_1_0_avg;
  float particles_2_5_avg;
  float particles_5_0_avg;
  float particles_10_avg;
  int reading_count;
};

// ========== GLOBALNE PROMENLJIVE ==========
HardwareSerial pmsSerial(1);
PMSData pmsData;
MinuteAverage currentMinute;
MinuteAverage lastMinuteAverage; // Poslednji izračunati minutni prosek

unsigned long lastReadingTime = 0;
const unsigned long READING_INTERVAL = 1000; // Čitaj svake sekunde
unsigned long minuteStartTime = 0;
const unsigned long MINUTE_DURATION = 60000; // 1 minut čitanja
const unsigned long SUSPEND_DURATION = 60000; // 1 minut suspend

enum SensorState {
  STATE_READING,
  STATE_SUSPENDED
};

SensorState currentState = STATE_READING;

// ========== FUNKCIJE ==========
void calculateChecksum() {
  uint16_t sum = 0;
  for(int i = 0; i < 30; i++) {
    sum += pmsa003i_buffer[i];
  }
  pmsa003i_buffer[30] = (sum >> 8) & 0xFF;
  pmsa003i_buffer[31] = sum & 0xFF;
}

void updateI2CBufferFromAverage(MinuteAverage* avg) {
  // Start bytes
  pmsa003i_buffer[0] = 0x42;
  pmsa003i_buffer[1] = 0x4D;
  
  // Frame length = 28 (0x001C)
  pmsa003i_buffer[2] = 0x00;
  pmsa003i_buffer[3] = 0x1C;
  
  // PM standard concentrations (big-endian) - koristi zaokružene vrednosti
  uint16_t pm1 = (uint16_t)(avg->pm1_0_avg + 0.5);
  uint16_t pm25 = (uint16_t)(avg->pm2_5_avg + 0.5);
  uint16_t pm10 = (uint16_t)(avg->pm10_avg + 0.5);
  
  pmsa003i_buffer[4] = (pm1 >> 8) & 0xFF;
  pmsa003i_buffer[5] = pm1 & 0xFF;
  
  pmsa003i_buffer[6] = (pm25 >> 8) & 0xFF;
  pmsa003i_buffer[7] = pm25 & 0xFF;
  
  pmsa003i_buffer[8] = (pm10 >> 8) & 0xFF;
  pmsa003i_buffer[9] = pm10 & 0xFF;
  
  // PM environmental concentrations (standard + 1)
  pmsa003i_buffer[10] = ((pm1 + 1) >> 8) & 0xFF;
  pmsa003i_buffer[11] = (pm1 + 1) & 0xFF;
  
  pmsa003i_buffer[12] = ((pm25 + 1) >> 8) & 0xFF;
  pmsa003i_buffer[13] = (pm25 + 1) & 0xFF;
  
  pmsa003i_buffer[14] = ((pm10 + 1) >> 8) & 0xFF;
  pmsa003i_buffer[15] = (pm10 + 1) & 0xFF;
  
  // Particle counts iz proseka (zaokruženo)
  uint16_t particles_0_3 = (uint16_t)(avg->particles_0_3_avg + 0.5);
  uint16_t particles_0_5 = (uint16_t)(avg->particles_0_5_avg + 0.5);
  uint16_t particles_1_0 = (uint16_t)(avg->particles_1_0_avg + 0.5);
  uint16_t particles_2_5 = (uint16_t)(avg->particles_2_5_avg + 0.5);
  uint16_t particles_5_0 = (uint16_t)(avg->particles_5_0_avg + 0.5);
  uint16_t particles_10 = (uint16_t)(avg->particles_10_avg + 0.5);
  
  pmsa003i_buffer[16] = (particles_0_3 >> 8) & 0xFF;
  pmsa003i_buffer[17] = particles_0_3 & 0xFF;
  
  pmsa003i_buffer[18] = (particles_0_5 >> 8) & 0xFF;
  pmsa003i_buffer[19] = particles_0_5 & 0xFF;
  
  pmsa003i_buffer[20] = (particles_1_0 >> 8) & 0xFF;
  pmsa003i_buffer[21] = particles_1_0 & 0xFF;
  
  pmsa003i_buffer[22] = (particles_2_5 >> 8) & 0xFF;
  pmsa003i_buffer[23] = particles_2_5 & 0xFF;
  
  pmsa003i_buffer[24] = (particles_5_0 >> 8) & 0xFF;
  pmsa003i_buffer[25] = particles_5_0 & 0xFF;
  
  pmsa003i_buffer[26] = (particles_10 >> 8) & 0xFF;
  pmsa003i_buffer[27] = particles_10 & 0xFF;
  
  // Unused (0)
  pmsa003i_buffer[28] = 0x00;
  pmsa003i_buffer[29] = 0x00;
}

void onRequest() {
  // Koristi poslednji izračunati minutni prosek
  updateI2CBufferFromAverage(&lastMinuteAverage);
  calculateChecksum();
  
  Serial.print("I2C Request - Sending PM2.5 avg: ");
  Serial.print(lastMinuteAverage.pm2_5_avg, 1);
  Serial.println(" μg/m³");
  
  Wire.write(pmsa003i_buffer, 32);
}

void resetMinuteAverage(MinuteAverage* avg) {
  avg->pm1_0_avg = 0;
  avg->pm2_5_avg = 0;
  avg->pm10_avg = 0;
  avg->pm1_0_atmos_avg = 0;
  avg->pm2_5_atmos_avg = 0;
  avg->pm10_atmos_avg = 0;
  avg->particles_0_3_avg = 0;
  avg->particles_0_5_avg = 0;
  avg->particles_1_0_avg = 0;
  avg->particles_2_5_avg = 0;
  avg->particles_5_0_avg = 0;
  avg->particles_10_avg = 0;
  avg->reading_count = 0;
}

void addToMinuteAverage(MinuteAverage* avg, PMSData* data) {
  avg->pm1_0_avg += data->pm1_0;
  avg->pm2_5_avg += data->pm2_5;
  avg->pm10_avg += data->pm10;
  avg->pm1_0_atmos_avg += data->pm1_0_atmos;
  avg->pm2_5_atmos_avg += data->pm2_5_atmos;
  avg->pm10_atmos_avg += data->pm10_atmos;
  avg->particles_0_3_avg += data->particles_0_3;
  avg->particles_0_5_avg += data->particles_0_5;
  avg->particles_1_0_avg += data->particles_1_0;
  avg->particles_2_5_avg += data->particles_2_5;
  avg->particles_5_0_avg += data->particles_5_0;
  avg->particles_10_avg += data->particles_10;
  avg->reading_count++;
}

void calculateFinalAverages(MinuteAverage* avg) {
  if (avg->reading_count > 0) {
    avg->pm1_0_avg /= avg->reading_count;
    avg->pm2_5_avg /= avg->reading_count;
    avg->pm10_avg /= avg->reading_count;
    avg->pm1_0_atmos_avg /= avg->reading_count;
    avg->pm2_5_atmos_avg /= avg->reading_count;
    avg->pm10_atmos_avg /= avg->reading_count;
    avg->particles_0_3_avg /= avg->reading_count;
    avg->particles_0_5_avg /= avg->reading_count;
    avg->particles_1_0_avg /= avg->reading_count;
    avg->particles_2_5_avg /= avg->reading_count;
    avg->particles_5_0_avg /= avg->reading_count;
    avg->particles_10_avg /= avg->reading_count;
  }
}

bool readPMSData() {
  uint8_t buffer[32];
  int index = 0;
  
  while (pmsSerial.available() > 0) {
    uint8_t b = pmsSerial.read();
    
    if (index == 0 && b == 0x42) {
      buffer[index++] = b;
    } 
    else if (index == 1 && b == 0x4D) {
      buffer[index++] = b;
    }
    else if (index >= 2 && index < 32) {
      buffer[index++] = b;
    }
    
    if (index == 32) {
      uint16_t checksum = 0;
      for (int i = 0; i < 30; i++) {
        checksum += buffer[i];
      }
      
      uint16_t receivedChecksum = (buffer[30] << 8) | buffer[31];
      
      if (checksum == receivedChecksum) {
        pmsData.pm1_0 = (buffer[4] << 8) | buffer[5];
        pmsData.pm2_5 = (buffer[6] << 8) | buffer[7];
        pmsData.pm10 = (buffer[8] << 8) | buffer[9];
        pmsData.pm1_0_atmos = (buffer[10] << 8) | buffer[11];
        pmsData.pm2_5_atmos = (buffer[12] << 8) | buffer[13];
        pmsData.pm10_atmos = (buffer[14] << 8) | buffer[15];
        pmsData.particles_0_3 = (buffer[16] << 8) | buffer[17];
        pmsData.particles_0_5 = (buffer[18] << 8) | buffer[19];
        pmsData.particles_1_0 = (buffer[20] << 8) | buffer[21];
        pmsData.particles_2_5 = (buffer[22] << 8) | buffer[23];
        pmsData.particles_5_0 = (buffer[24] << 8) | buffer[25];
        pmsData.particles_10 = (buffer[26] << 8) | buffer[27];
        
        return true;
      } else {
        index = 0;
      }
    }
  }
  
  return false;
}

void setup() {
  Serial.begin(115200);
  
  // Inicijalizacija pinova
  pinMode(SUSPEND_PIN, OUTPUT);
  digitalWrite(SUSPEND_PIN, HIGH);
  
  // Inicijalizacija PMS senzora
  pmsSerial.begin(9600, SERIAL_8N1, PMS_RX_PIN, PMS_TX_PIN);
  
  // Reset minute average strukture
  resetMinuteAverage(&currentMinute);
  resetMinuteAverage(&lastMinuteAverage);
  
  minuteStartTime = millis();
  
  // I2C inicijalizacija
  Wire.begin(PMSA003I_ADDR);
  Wire.onRequest(onRequest);
  
  Serial.println("=== PMS9103M SENZOR SA I2C INTERFEJSOM ===");
  Serial.println("I2C Slave @ 0x12 (Adafruit 32-byte format)");
  Serial.println("Ready for Meshtastic...");
  delay(2000);
}

void loop() {
  unsigned long currentTime = millis();
  
  switch (currentState) {
    case STATE_READING:
      if (currentTime - minuteStartTime >= MINUTE_DURATION) {
        calculateFinalAverages(&currentMinute);
        
        // Sačuvaj poslednji minutni prosek za I2C
        lastMinuteAverage = currentMinute;
        
        Serial.print("Minute average calculated - PM2.5: ");
        Serial.print(lastMinuteAverage.pm2_5_avg, 1);
        Serial.println(" μg/m³");
        
        digitalWrite(SUSPEND_PIN, LOW);
        currentState = STATE_SUSPENDED;
        minuteStartTime = currentTime;
        
        resetMinuteAverage(&currentMinute);
      }
      
      if (currentTime - lastReadingTime >= READING_INTERVAL) {
        if (readPMSData()) {
          addToMinuteAverage(&currentMinute, &pmsData);
        }
        lastReadingTime = currentTime;
      }
      break;
      
    case STATE_SUSPENDED:
      if (currentTime - minuteStartTime >= SUSPEND_DURATION) {
        digitalWrite(SUSPEND_PIN, HIGH);
        delay(2000);
        
        pmsSerial.end();
        pmsSerial.begin(9600, SERIAL_8N1, PMS_RX_PIN, PMS_TX_PIN);
        
        currentState = STATE_READING;
        minuteStartTime = currentTime;
      }
      break;
  }
  
  delay(10);
}
