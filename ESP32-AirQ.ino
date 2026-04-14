#include <HardwareSerial.h>

// ========== KONFIGURACIJA PINOVA ==========
const int PMS_RX_PIN = 20;    // Default RX pin za PMS9103M
const int PMS_TX_PIN = 21;    // Default TX pin za PMS9103M
const int SUSPEND_PIN = 1;    // GPIO1 za suspend/resume senzora
                               // HIGH = senzor AKTIVAN
                               // LOW = senzor SUSPENDOVAN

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
void setup() {
  Serial.begin(115200);
  
  // Inicijalizacija pinova
  pinMode(SUSPEND_PIN, OUTPUT);
  digitalWrite(SUSPEND_PIN, HIGH); // Senzor AKTIVAN (HIGH)
  
  // Inicijalizacija PMS senzora
  pmsSerial.begin(9600, SERIAL_8N1, PMS_RX_PIN, PMS_TX_PIN);
  
  // Reset minute average strukture
  resetMinuteAverage(&currentMinute);
  
  minuteStartTime = millis();
  
  Serial.println("=== PMS9103M SENZOR SISTEM ===");
  Serial.print("RX Pin: GPIO"); Serial.println(PMS_RX_PIN);
  Serial.print("TX Pin: GPIO"); Serial.println(PMS_TX_PIN);
  Serial.print("Suspend Pin: GPIO"); Serial.println(SUSPEND_PIN);
  Serial.println("HIGH = AKTIVAN, LOW = SUSPENDOVAN");
  Serial.println("=============================");
  delay(2000); // Vreme za stabilizaciju senzora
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
  
  // Traži start bajtove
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
    
    // Ako imamo kompletan frame
    if (index == 32) {
      // Provjeri checksum
      uint16_t checksum = 0;
      for (int i = 0; i < 30; i++) {
        checksum += buffer[i];
      }
      
      uint16_t receivedChecksum = (buffer[30] << 8) | buffer[31];
      
      if (checksum == receivedChecksum) {
        // Parsiraj podatke - BIG ENDIAN format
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
        index = 0; // Reset za novi frame
      }
    }
  }
  
  return false;
}

void printMinuteAverage(MinuteAverage* avg) {
  Serial.println("==========================================");
  Serial.println("MINUTNI PROSEK SENZORA PMS9103M");
  Serial.println("==========================================");
  
  Serial.print("PM1.0:        "); 
  Serial.print(avg->pm1_0_avg, 1); 
  Serial.println(" μg/m³");
  
  Serial.print("PM2.5:        "); 
  Serial.print(avg->pm2_5_avg, 1); 
  Serial.println(" μg/m³");
  
  Serial.print("PM10:         "); 
  Serial.print(avg->pm10_avg, 1); 
  Serial.println(" μg/m³");
  
  Serial.print("PM1.0 (atmos): "); 
  Serial.print(avg->pm1_0_atmos_avg, 1); 
  Serial.println(" μg/m³");
  
  Serial.print("PM2.5 (atmos): "); 
  Serial.print(avg->pm2_5_atmos_avg, 1); 
  Serial.println(" μg/m³");
  
  Serial.print("PM10 (atmos):  "); 
  Serial.print(avg->pm10_atmos_avg, 1); 
  Serial.println(" μg/m³");
  
  Serial.println("------------------------------------------");
  Serial.println("KONCENTRACIJA ČESTICA (u 0.1L):");
  
  Serial.print(">0.3 μm:      "); 
  Serial.print(avg->particles_0_3_avg, 0); 
  Serial.println(" čestica");
  
  Serial.print(">0.5 μm:      "); 
  Serial.print(avg->particles_0_5_avg, 0); 
  Serial.println(" čestica");
  
  Serial.print(">1.0 μm:      "); 
  Serial.print(avg->particles_1_0_avg, 0); 
  Serial.println(" čestica");
  
  Serial.print(">2.5 μm:      "); 
  Serial.print(avg->particles_2_5_avg, 0); 
  Serial.println(" čestica");
  
  Serial.print(">5.0 μm:      "); 
  Serial.print(avg->particles_5_0_avg, 0); 
  Serial.println(" čestica");
  
  Serial.print(">10.0 μm:     "); 
  Serial.print(avg->particles_10_avg, 0); 
  Serial.println(" čestica");
  
  Serial.println("------------------------------------------");
  Serial.print("Broj očitanja: "); 
  Serial.println(avg->reading_count);
  Serial.print("Status: ");
  Serial.println((currentState == STATE_READING) ? "ČITANJE" : "SUSPEND");
  Serial.println("==========================================");
  Serial.println();
}

void loop() {
  unsigned long currentTime = millis();
  
  switch (currentState) {
    case STATE_READING:
      // Proveri da li je prošao minut čitanja
      if (currentTime - minuteStartTime >= MINUTE_DURATION) {
        // Izračunaj proseke za prethodni minut
        calculateFinalAverages(&currentMinute);
        
        // Prikaži minutni prosek
        printMinuteAverage(&currentMinute);
        
        // Prebaci u suspend stanje
        digitalWrite(SUSPEND_PIN, LOW); // Suspend senzora (LOW)
        currentState = STATE_SUSPENDED;
        minuteStartTime = currentTime;
        
        // Resetuj podatke za sledeći ciklus
        resetMinuteAverage(&currentMinute);
      }
      
      // Čitaj podatke svake sekunde
      if (currentTime - lastReadingTime >= READING_INTERVAL) {
        if (readPMSData()) {
          addToMinuteAverage(&currentMinute, &pmsData);
        }
        lastReadingTime = currentTime;
      }
      break;
      
    case STATE_SUSPENDED:
      // Proveri da li je prošao minut suspendovanja
      if (currentTime - minuteStartTime >= SUSPEND_DURATION) {
        // Aktiviraj senzor ponovo
        digitalWrite(SUSPEND_PIN, HIGH); // Aktiviraj senzor (HIGH)
        
        // Sačekaj malo da se senzor stabilizuje
        delay(2000);
        
        // Resetuj serijski port
        pmsSerial.end();
        pmsSerial.begin(9600, SERIAL_8N1, PMS_RX_PIN, PMS_TX_PIN);
        
        // Prebaci u stanje čitanja
        currentState = STATE_READING;
        minuteStartTime = currentTime;
      }
      break;
  }
  
  delay(10); // Mala pauza za stabilnost
}
