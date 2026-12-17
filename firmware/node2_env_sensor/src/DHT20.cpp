//
//    FILE: DHT20.cpp
//  AUTHOR: Rob Tillaart
// VERSION: 0.2.2
// PURPOSE: Arduino library for DHT20 I2C temperature and humidity sensor.

#include "DHT20.h"

#define DHT20_WIRE_TIME_OUT         250000    //  microseconds

const uint8_t DHT20_ADDRESS = 0x38;

DHT20::DHT20(TwoWire *wire)
{
  _wire        = wire;
  _temperature = 0;
  _humidity    = 0;
  _humOffset   = 0;
  _tempOffset  = 0;
  _status      = DHT20_OK;
  _lastRequest = 0;
  _lastRead    = 0;
}

bool DHT20::begin()
{
  _wire->begin();
  return isConnected();
}

#if defined(ESP8266) || defined(ESP32)
bool DHT20::begin(const uint8_t dataPin, const uint8_t clockPin)
{
  if ((dataPin < 255) && (clockPin < 255))
  {
    _wire->begin(dataPin, clockPin);
  } else {
    _wire->begin();
  }
  return isConnected();
}
#endif

bool DHT20::isConnected()
{
  _wire->beginTransmission(DHT20_ADDRESS);
  int rv = _wire->endTransmission();
  return rv == 0;
}

uint8_t DHT20::getAddress()
{
  return DHT20_ADDRESS;
}

uint8_t DHT20::resetSensor()
{
  uint8_t count = 255;
  if ((readStatus() & 0x18) != 0x18)
  {
    count++;
    if (_resetRegister(0x1B)) count++;
    if (_resetRegister(0x1C)) count++;
    if (_resetRegister(0x1E)) count++;
    delay(10);
  }
  return count;
}

int DHT20::read()
{
  if (millis() - _lastRead < 1000)
  {
    return DHT20_ERROR_LASTREAD;
  }

  int status = requestData();
  if (status < 0) return status;
  uint32_t startMs = millis();
  while (isMeasuring())
  {
    if (millis() - startMs > 250) return DHT20_ERROR_READ_TIMEOUT;
    yield();
  }
  status = readData();
  if (status < 0) return status;

  return convert();
}

int DHT20::requestData()
{
  resetSensor();

  _wire->beginTransmission(DHT20_ADDRESS);
  _wire->write(0xAC);
  _wire->write(0x33);
  _wire->write(0x00);
  int rv = _wire->endTransmission();

  _lastRequest = millis();
  return rv;
}

int DHT20::readData()
{
  const uint8_t length = 7;
  int bytes = _wire->requestFrom(DHT20_ADDRESS, length);

  if (bytes == 0)     return DHT20_ERROR_CONNECT;
  if (bytes < length) return DHT20_MISSING_BYTES;

  bool allZero = true;
  for (int i = 0; i < bytes; i++)
  {
    _bits[i] = _wire->read();
    allZero = allZero && (_bits[i] == 0);
  }
  if (allZero) return DHT20_ERROR_BYTES_ALL_ZERO;

  _lastRead = millis();
  return bytes;
}

int DHT20::convert()
{
  _status      = _bits[0];
  uint32_t raw = _bits[1];
  raw <<= 8;
  raw += _bits[2];
  raw <<= 4;
  raw += (_bits[3] >> 4);
  _humidity = raw * 9.5367431640625e-5;

  raw = (_bits[3] & 0x0F);
  raw <<= 8;
  raw += _bits[4];
  raw <<= 8;
  raw += _bits[5];
  _temperature = raw * 1.9073486328125e-4 - 50;

  uint8_t _crc = _crc8(_bits, 6);
  if (_crc != _bits[6]) return DHT20_ERROR_CHECKSUM;

  return DHT20_OK;
}

float DHT20::getHumidity()
{
  return _humidity + _humOffset;
}

float DHT20::getTemperature()
{
  return _temperature + _tempOffset;
}

void DHT20::setHumOffset(float offset)
{
  _humOffset = offset;
}

void DHT20::setTempOffset(float offset)
{
  _tempOffset = offset;
}

float DHT20::getHumOffset()
{
  return _humOffset;
}

float DHT20::getTempOffset()
{
  return _tempOffset;
}

uint8_t DHT20::readStatus()
{
  _wire->requestFrom(DHT20_ADDRESS, (uint8_t)1);
  delay(1);
  return (uint8_t) _wire->read();
}

bool DHT20::isCalibrated()
{
  return (readStatus() & 0x08) == 0x08;
}

bool DHT20::isMeasuring()
{
  return (readStatus() & 0x80) == 0x80;
}

bool DHT20::isIdle()
{
  return (readStatus() & 0x80) == 0x00;
}

int DHT20::internalStatus()
{
  return _status;
}

uint32_t DHT20::lastRead()
{
  return _lastRead;
}

uint32_t DHT20::lastRequest()
{
  return _lastRequest;
}

uint8_t DHT20::_crc8(uint8_t *ptr, uint8_t len)
{
  uint8_t crc = 0xFF;
  while(len--)
  {
    crc ^= *ptr++;
    for (uint8_t i = 0; i < 8; i++)
    {
      if (crc & 0x80)
      {
        crc <<= 1;
        crc ^= 0x31;
      }
      else
      {
        crc <<= 1;
      }
    }
  }
  return crc;
}

bool DHT20::_resetRegister(uint8_t reg)
{
  uint8_t value[3];
  _wire->beginTransmission(DHT20_ADDRESS);
  _wire->write(reg);
  _wire->write(0x00);
  _wire->write(0x00);
  if (_wire->endTransmission() != 0) return false;
  delay(5);

  int bytes = _wire->requestFrom(DHT20_ADDRESS, (uint8_t)3);
  for (int i = 0; i < bytes; i++)
  {
    value[i] = _wire->read();
  }
  delay(10);

  _wire->beginTransmission(DHT20_ADDRESS);
  _wire->write(0xB0 | reg);
  _wire->write(value[1]);
  _wire->write(value[2]);
  if (_wire->endTransmission() != 0) return false;
  delay(5);
  return true;
}
