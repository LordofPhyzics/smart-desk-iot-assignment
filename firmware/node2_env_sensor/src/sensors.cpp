#include "sensors.h"
#include "DHT20.h"
#include <Wire.h>

static DHT20 dht20(&Wire);
static bool dht20_detected = false;

void initSensors() {
    Serial.println("[Node 2 Sensors] Initializing hardware buses and pins...");

    // 1. Initialize I2C for DHT20
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    delay(100);

    dht20_detected = dht20.begin();
    if (dht20_detected) {
        Serial.println("[Node 2 Sensors] DHT20 detected successfully on I2C (0x38).");
    } else {
        Serial.println("[Node 2 Sensors] WARNING: DHT20 not found on I2C (0x38). Check wiring!");
    }

    // 2. Initialize MS-CDS05 Analog pin on ADC1
    pinMode(PIN_MSCDS05_AO, INPUT);
    analogReadResolution(12); // ESP32-S3 default 12-bit ADC (0..4095)
    analogSetAttenuation(ADC_11db); // Full range 0 - ~3.1V

    // 3. Initialize PIR AM312 pin
    pinMode(PIN_PIR_PRESENCE, INPUT);

    // 4. Status LED
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

    Serial.println("[Node 2 Sensors] MS-CDS05 configured on A0 (GPIO 1 / ADC1_CH0).");
    Serial.println("[Node 2 Sensors] AM312 PIR configured on GPIO 18.");
}

float readLightSensorLux() {
    // Take multiple samples to smooth out ADC noise
    uint32_t sum = 0;
    const int SAMPLES = 8;
    for (int i = 0; i < SAMPLES; i++) {
        sum += analogRead(PIN_MSCDS05_AO);
        delayMicroseconds(200);
    }
    int raw_adc = sum / SAMPLES;

    // Module MS-CDS05 with CdS photoresistor:
    // - Bright light -> CdS resistance drops -> AO voltage decreases (raw_adc drops towards 0)
    // - Total darkness -> CdS resistance rises -> AO voltage increases (raw_adc rises towards 4095)
    // Invert so that higher brightness yields higher lux value:
    int brightness = 4095 - raw_adc;
    if (brightness < 0) brightness = 0;

    // Map to realistic indoor desk lux range (0 to 1000 lux)
    // Standard reading desk is ~300-500 lux; dim is <150 lux; bright daylight is >800 lux
    float lux = (float)brightness * 1000.0f / 4095.0f;
    return lux;
}

bool readPresence() {
    return (digitalRead(PIN_PIR_PRESENCE) == HIGH);
}

bool readAllSensors(SensorPacket &packet) {
    // Read DHT20 Temperature & Humidity
    if (dht20_detected) {
        int status = dht20.read();
        if (status == DHT20_OK) {
            packet.temperature = dht20.getTemperature();
            packet.humidity    = dht20.getHumidity();
        } else {
            // Retry once
            delay(50);
            if (dht20.read() == DHT20_OK) {
                packet.temperature = dht20.getTemperature();
                packet.humidity    = dht20.getHumidity();
            }
        }
    } else {
        // Fallback default if sensor not plugged
        packet.temperature = 28.5f;
        packet.humidity    = 60.0f;
    }

    // Read MS-CDS05 Light lux
    packet.light_lux = readLightSensorLux();

    // Read PIR Presence
    packet.presence = readPresence();

    packet.timestamp_ms = millis();

    return true;
}
