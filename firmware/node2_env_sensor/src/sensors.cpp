#include "sensors.h"
#include "DHT20.h"
#include <Wire.h>

#define BH1750_I2C_ADDR     0x23
#define BH1750_CONT_HIRES   0x10

static DHT20 dht20(&Wire);
bool g_hasDHT20  = false;
bool g_hasBH1750 = false;

// Check if an I2C device acknowledges at the given 7-bit address
static bool probeI2CAddress(uint8_t addr) {
    Wire.beginTransmission(addr);
    return (Wire.endTransmission() == 0);
}

// Configure BH1750 digital light sensor in Continuous High-Resolution Mode
static bool initBH1750() {
    if (!probeI2CAddress(BH1750_I2C_ADDR)) return false;
    Wire.beginTransmission(BH1750_I2C_ADDR);
    Wire.write(BH1750_CONT_HIRES);
    return (Wire.endTransmission() == 0);
}

void scanNode2I2CBus() {
    Serial.println("------------------------------------------------------");
    Serial.printf("[I2C Scanner] Scanning SDA=GPIO%d, SCL=GPIO%d...\n", PIN_I2C_SDA, PIN_I2C_SCL);
    int found = 0;
    g_hasDHT20  = false;
    g_hasBH1750 = false;

    for (uint8_t addr = 1; addr < 127; addr++) {
        if (probeI2CAddress(addr)) {
            found++;
            Serial.printf("  -> Found I2C device at 0x%02X", addr);
            if (addr == 0x38) {
                Serial.print(" [DHT20 Temp/Humi Sensor]");
                g_hasDHT20 = true;
            } else if (addr == BH1750_I2C_ADDR) {
                Serial.print(" [BH1750 Digital Light Sensor]");
                g_hasBH1750 = true;
            }
            Serial.println();
        }
    }

    if (found == 0) {
        Serial.println("  -> No I2C devices found! Check Grove I2C wiring (SDA=11, SCL=12).");
    } else {
        Serial.printf("[I2C Scanner] Total I2C devices detected: %d\n", found);
    }
    Serial.println("------------------------------------------------------");
}

void initSensors() {
    Serial.println("[Node 2 Sensors] Initializing hardware buses and pins...");

    // 1. Initialize I2C bus and scan for DHT20 (0x38) and BH1750 (0x23)
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    delay(100);
    scanNode2I2CBus();

    if (g_hasDHT20) {
        dht20.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Serial.println("[Node 2 Sensors] DHT20 initialized on I2C (0x38).");
    }

    if (g_hasBH1750) {
        initBH1750();
        Serial.println("[Node 2 Sensors] BH1750 initialized on I2C (0x23).");
    }

    // 2. Initialize MS-CDS05 Analog light sensor on ADC1 (A0 / GPIO 1)
    pinMode(PIN_MSCDS05_AO, INPUT);
    analogReadResolution(12);       // 12-bit ADC resolution (0..4095)
    analogSetAttenuation(ADC_11db); // Full voltage range 0..3.1V

    // 3. Initialize PIR AM312 Digital Presence pin (GPIO 18)
    pinMode(PIN_PIR_PRESENCE, INPUT);

    // 4. Initialize Onboard Status LED (GPIO 48)
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

    Serial.printf("[Node 2 Sensors] Light Source: %s | PIR Pin: GPIO %d\n",
                  g_hasBH1750 ? "BH1750 (I2C 0x23)" : "MS-CDS05 (Analog A0/GPIO1)",
                  PIN_PIR_PRESENCE);
}

float readLightSensorLux() {
    // Option A: Read digital lux from BH1750 over I2C if connected
    if (g_hasBH1750) {
        if (Wire.requestFrom((uint8_t)BH1750_I2C_ADDR, (uint8_t)2) == 2) {
            uint16_t raw = ((uint16_t)Wire.read() << 8) | Wire.read();
            return (float)raw / 1.2f; // Standard BH1750 conversion factor
        }
    }

    // Option B: Read analog voltage from MS-CDS05 photoresistor on A0 (GPIO 1)
    uint32_t sum = 0;
    const int SAMPLES = 8;
    for (int i = 0; i < SAMPLES; i++) {
        sum += analogRead(PIN_MSCDS05_AO);
        delayMicroseconds(200);
    }
    int raw_adc = sum / SAMPLES;

    // Bright light lowers CdS resistance -> lower AO voltage -> invert 0..4095
    int brightness = 4095 - raw_adc;
    if (brightness < 0) brightness = 0;

    // Map to indoor desk illuminance range (0..1000 lux)
    return (float)brightness * 1000.0f / 4095.0f;
}

bool readPresence() {
    return (digitalRead(PIN_PIR_PRESENCE) == HIGH);
}

bool readAllSensors(SensorPacket &packet) {
    // Hot-plug check for DHT20 if not initially connected at boot
    if (!g_hasDHT20 && probeI2CAddress(0x38)) {
        g_hasDHT20 = true;
        dht20.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Serial.println("[Node 2 Sensors] Hot-plugged DHT20 detected at 0x38!");
    }

    // 1. Read DHT20 Temperature & Humidity
    if (g_hasDHT20) {
        int status = dht20.read();
        if (status != DHT20_OK) {
            delay(50);
            status = dht20.read(); // Retry once
        }
        if (status == DHT20_OK) {
            float t = dht20.getTemperature();
            float h = dht20.getHumidity();
            if (!isnan(t) && !isnan(h)) {
                packet.temperature = t;
                packet.humidity    = h;
            }
        }
    } else {
        // Fallback default values when testing without DHT20 attached
        packet.temperature = 28.5f;
        packet.humidity    = 60.0f;
    }

    // 2. Read Ambient Light Intensity (lux)
    packet.light_lux = readLightSensorLux();

    // 3. Read PIR Human Presence (true/false)
    packet.presence = readPresence();

    // 4. Stamp current sender uptime in milliseconds
    packet.timestamp_ms = millis();
    return true;
}
