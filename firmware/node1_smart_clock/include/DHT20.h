#pragma once
//
//    FILE: DHT20.h
//  AUTHOR: Rob Tillaart
// PURPOSE: Arduino library for DHT20 I2C temperature and humidity sensor.
// VERSION: 0.2.2
//     URL: https://github.com/RobTillaart/DHT20
//

#include "Arduino.h"
#include "Wire.h"

#define DHT20_LIB_VERSION                    (F("0.2.2"))

#define DHT20_OK                             0
#define DHT20_ERROR_CHECKSUM                -10
#define DHT20_ERROR_CONNECT                 -11
#define DHT20_MISSING_BYTES                 -12
#define DHT20_ERROR_BYTES_ALL_ZERO          -13
#define DHT20_ERROR_READ_TIMEOUT            -14
#define DHT20_ERROR_LASTREAD                -15


class DHT20
{
public:
  DHT20(TwoWire *wire = &Wire);

#if defined(ESP8266) || defined(ESP32)
  bool     begin(const uint8_t dataPin, const uint8_t clockPin);
#endif
  bool     begin();
  bool     isConnected();
  uint8_t  getAddress();

  int      requestData();
  int      readData();
  int      convert();

  int      read();
  float    getHumidity();
  float    getTemperature();

  void     setHumOffset(float offset = 0);
  void     setTempOffset(float offset = 0);
  float    getHumOffset();
  float    getTempOffset();

  uint8_t  readStatus();
  bool     isCalibrated();
  bool     isMeasuring();
  bool     isIdle();
  int      internalStatus();

  uint32_t lastRead();
  uint32_t lastRequest();

  uint8_t  resetSensor();

private:
  float    _humidity;
  float    _temperature;
  float    _humOffset;
  float    _tempOffset;

  uint8_t  _status;
  uint32_t _lastRequest;
  uint32_t _lastRead;
  uint8_t  _bits[7];

  uint8_t  _crc8(uint8_t *ptr, uint8_t len);
  bool     _resetRegister(uint8_t reg);

  TwoWire* _wire;
};
