/**************************************************************************/
/*!
    @file     Adafruit_ADS1X15.cpp
    @author   K.Townsend (Adafruit Industries)

    @mainpage Adafruit ADS1X15 ADC Breakout Driver

    @section intro_sec Introduction

    This is a library for the Adafruit ADS1X15 ADC breakout boards.

    Adafruit invests time and resources providing this open source code,
    please support Adafruit and open-source hardware by purchasing
    products from Adafruit!

    @section author Author

    Written by Kevin "KTOWN" Townsend for Adafruit Industries.

    @section  HISTORY

    v1.0  - First release
    v1.1  - Added ADS1115 support - W. Earl
    v2.0  - Refactor - C. Nelson

    @section license License

    BSD license, all text here must be included in any redistribution
*/
/**************************************************************************/
#include "Adafruit_ADS1X15.h"

/// Extra wait time after the rate-aware delay before a read fails
static constexpr uint32_t ADS1X15_CONVERSION_TIMEOUT_MS = 250;

/**************************************************************************/
/*!
    @brief  Instantiates a new ADS1015 class w/appropriate properties
*/
/**************************************************************************/
Adafruit_ADS1015::Adafruit_ADS1015() {
  m_bitShift = 4;
  m_dataRate = RATE_ADS1015_1600SPS;
  setGain(GAIN_TWOTHIRDS); /* +/- 6.144V range (limited to VDD +0.3V max!) */
}

/**************************************************************************/
/*!
    @brief  Instantiates a new ADS1115 class w/appropriate properties
*/
/**************************************************************************/
Adafruit_ADS1115::Adafruit_ADS1115() {
  m_bitShift = 0;
  m_dataRate = RATE_ADS1115_128SPS;
  setGain(GAIN_TWOTHIRDS); /* +/- 6.144V range (limited to VDD +0.3V max!) */
}

/**************************************************************************/
/*!
    @brief  Sets up the HW (reads coefficients values, etc.)

    @param i2c_addr I2C address of device
    @param wire I2C bus

    @return true if successful, otherwise false
*/
/**************************************************************************/
bool Adafruit_ADS1X15::begin(uint8_t i2c_addr, TwoWire *wire) {
  m_error = false;
  m_i2c_dev = Adafruit_I2CDevice(i2c_addr, wire);
  if (!m_i2c_dev.begin()) {
    m_error = true;
    return false;
  }
  return true;
}

/**************************************************************************/
/*!
    @brief  Sets the gain and input voltage range

    @param gain gain setting to use
*/
/**************************************************************************/
void Adafruit_ADS1X15::setGain(adsGain_t gain) {
  m_gain = gain;
  m_voltsPerCount = getFsRange() / (32768 >> m_bitShift);
}

/**************************************************************************/
/*!
    @brief  Gets a gain and input voltage range

    @return the gain setting
*/
/**************************************************************************/
adsGain_t Adafruit_ADS1X15::getGain() { return m_gain; }

/**************************************************************************/
/*!
    @brief  Sets the data rate

    @param rate the data rate to use
*/
/**************************************************************************/
void Adafruit_ADS1X15::setDataRate(uint16_t rate) {
  m_dataRate = rate & ADS1X15_REG_CONFIG_RATE_MASK;
}

/**************************************************************************/
/*!
    @brief  Gets the current data rate

    @return the data rate
*/
/**************************************************************************/
uint16_t Adafruit_ADS1X15::getDataRate() { return m_dataRate; }

/**************************************************************************/
/*!
    @brief  Gets a single-ended ADC reading from the specified channel

    @param channel ADC channel to read

    @return the ADC reading, or ADS1X15_READ_ERROR on an invalid channel,
            timeout or I2C failure
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_SingleEnded(uint8_t channel) {
  if (channel > 3) {
    m_error = true;
    return ADS1X15_READ_ERROR;
  }
  return readADC(MUX_BY_CHANNEL[channel]);
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN0) and N (AIN1) input.  Generates
            a signed value since the difference can be either
            positive or negative.

    @return the ADC reading, or ADS1X15_READ_ERROR on a timeout or I2C
            failure
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_0_1() {
  return readADC(ADS1X15_REG_CONFIG_MUX_DIFF_0_1);
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN0) and N (AIN3) input.  Generates
            a signed value since the difference can be either
            positive or negative.
    @return the ADC reading, or ADS1X15_READ_ERROR on a timeout or I2C
            failure
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_0_3() {
  return readADC(ADS1X15_REG_CONFIG_MUX_DIFF_0_3);
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN1) and N (AIN3) input.  Generates
            a signed value since the difference can be either
            positive or negative.
    @return the ADC reading, or ADS1X15_READ_ERROR on a timeout or I2C
            failure
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_1_3() {
  return readADC(ADS1X15_REG_CONFIG_MUX_DIFF_1_3);
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN2) and N (AIN3) input.  Generates
            a signed value since the difference can be either
            positive or negative.

    @return the ADC reading, or ADS1X15_READ_ERROR on a timeout or I2C
            failure
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_2_3() {
  return readADC(ADS1X15_REG_CONFIG_MUX_DIFF_2_3);
}

/**************************************************************************/
/*!
    @brief  Sets up the comparator to operate in basic mode, causing the
            ALERT/RDY pin to assert (go from high to low) when the ADC
            value exceeds the specified threshold.

            This will also set the ADC in continuous conversion mode.

    An invalid channel sets lastError() and writes no registers. This
    overrides the RDY-mode threshold configuration and sets Lo_thresh to
    0x0000.

    @param channel ADC channel to use (0 to 3)
    @param threshold comparator threshold
*/
/**************************************************************************/
void Adafruit_ADS1X15::startComparator_SingleEnded(uint8_t channel,
                                                   int16_t threshold) {
  m_error = false;
  if (channel > 3) {
    m_error = true;
    return;
  }

  // Start with default values
  uint16_t config =
      ADS1X15_REG_CONFIG_CQUE_1CONV |   // Comparator enabled and asserts on 1
                                        // match
      ADS1X15_REG_CONFIG_CLAT_LATCH |   // Latching mode
      ADS1X15_REG_CONFIG_CPOL_ACTVLOW | // Alert/Rdy active low   (default val)
      ADS1X15_REG_CONFIG_CMODE_TRAD |   // Traditional comparator (default val)
      ADS1X15_REG_CONFIG_MODE_CONTIN;   // Continuous conversion mode

  // Set PGA/voltage range
  config |= m_gain;

  // Set data rate
  config |= m_dataRate;

  config |= MUX_BY_CHANNEL[channel];

  // Set the high threshold register
  // Shift 12-bit results left 4 bits for the ADS1015
  if (!writeRegister(ADS1X15_REG_POINTER_HITHRESH,
                     (uint16_t)threshold << m_bitShift)) {
    return;
  }

  // Set the low threshold register
  if (!writeRegister(ADS1X15_REG_POINTER_LOWTHRESH, 0x0000)) {
    return;
  }

  // Write config register to the ADC
  writeRegister(ADS1X15_REG_POINTER_CONFIG, config);
}

/**************************************************************************/
/*!
    @brief  In order to clear the comparator, we need to read the
            conversion results.  This function reads the last conversion
            results without changing the config value.

    @return the last ADC reading, or ADS1X15_READ_ERROR on an I2C failure
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::getLastConversionResults() {
  m_error = false;
  // Read the conversion results
  uint16_t value = 0;
  if (!readRegister(ADS1X15_REG_POINTER_CONVERT, &value)) {
    return ADS1X15_READ_ERROR;
  }
  uint16_t res = value >> m_bitShift;
  if (m_bitShift == 0) {
    return (int16_t)res;
  } else {
    // Shift 12-bit results right 4 bits for the ADS1015,
    // making sure we keep the sign bit intact
    if (res > 0x07FF) {
      // negative number - extend the sign to 16th bit
      res |= 0xF000;
    }
    return (int16_t)res;
  }
}

/**************************************************************************/
/*!
    @brief  Return the current fs range for the configured gain

    @return the fsRange for the configured gain, or 0.0f for an unknown gain
*/
/**************************************************************************/
float Adafruit_ADS1X15::getFsRange() {
  // see data sheet Table 3
  switch (m_gain) {
  case GAIN_TWOTHIRDS:
    return 6.144f;
  case GAIN_ONE:
    return 4.096f;
  case GAIN_TWO:
    return 2.048f;
  case GAIN_FOUR:
    return 1.024f;
  case GAIN_EIGHT:
    return 0.512f;
  case GAIN_SIXTEEN:
    return 0.256f;
  default:
    return 0.0f;
  }
}

/**************************************************************************/
/*!
    @brief  Compute volts for the given raw counts.

    @param counts the ADC reading in raw counts

    @return the ADC reading in volts
*/
/**************************************************************************/
float Adafruit_ADS1X15::computeVolts(int16_t counts) {
  return counts * m_voltsPerCount;
}

/**************************************************************************/
/*!
    @brief  Non-blocking start conversion function

    Call getLastConversionResults() once conversionComplete() returns true.
    In continuous mode, getLastConversionResults() will always return the
    latest result.
    ALERT/RDY pin is set to RDY mode, and a 8us pulse is generated every
    time new data is ready. This rewrites Hi_thresh to 0x8000 and Lo_thresh
    to 0x0000. The blocking readADC_* readers do not touch the thresholds.

    @param mux mux field value
    @param continuous continuous if set, otherwise single shot
*/
/**************************************************************************/
void Adafruit_ADS1X15::startADCReading(uint16_t mux, bool continuous) {
  m_error = false;

  // Start with default values
  uint16_t config =
      ADS1X15_REG_CONFIG_CQUE_1CONV |   // Set CQUE to any value other than
                                        // None so we can use it in RDY mode
      ADS1X15_REG_CONFIG_CLAT_NONLAT |  // Non-latching (default val)
      ADS1X15_REG_CONFIG_CPOL_ACTVLOW | // Alert/Rdy active low   (default val)
      ADS1X15_REG_CONFIG_CMODE_TRAD;    // Traditional comparator (default val)

  if (continuous) {
    config |= ADS1X15_REG_CONFIG_MODE_CONTIN;
  } else {
    config |= ADS1X15_REG_CONFIG_MODE_SINGLE;
  }

  // Set PGA/voltage range
  config |= m_gain;

  // Set data rate
  config |= m_dataRate;

  // Set channels
  config |= mux;

  // Set 'start single-conversion' bit
  config |= ADS1X15_REG_CONFIG_OS_SINGLE;

  // Set ALERT/RDY to RDY mode before starting the conversion.
  if (!writeRegister(ADS1X15_REG_POINTER_HITHRESH, 0x8000)) {
    return;
  }
  if (!writeRegister(ADS1X15_REG_POINTER_LOWTHRESH, 0x0000)) {
    return;
  }

  // Write config register (starts the conversion).
  writeRegister(ADS1X15_REG_POINTER_CONFIG, config);
}

/**************************************************************************/
/*!
    @brief  Returns true if conversion is complete, false otherwise.

    The OS bit is valid only in single-shot (power-down) mode. In continuous
    mode use the ALERT/RDY pin. Returns false on an I2C error and sets
    lastError().

    @return True if conversion is complete, false otherwise.
*/
/**************************************************************************/
bool Adafruit_ADS1X15::conversionComplete() {
  m_error = false;
  uint16_t config = 0;
  if (!readRegister(ADS1X15_REG_POINTER_CONFIG, &config)) {
    return false;
  }
  return (config & ADS1X15_REG_CONFIG_OS_MASK) != 0;
}

/**************************************************************************/
/*!
    @brief  Returns true if the last I/O operation failed.

    Set by an invalid channel, an I2C failure or a conversion timeout.
    Cleared at the start of each public method that uses the I2C bus.

    @return True if the last I/O operation failed, otherwise false.
*/
/**************************************************************************/
bool Adafruit_ADS1X15::lastError() { return m_error; }

/**************************************************************************/
/*!
    @brief  Returns the conversion time in whole milliseconds.

    Rounded up for the selected device and data rate.

    @return the conversion time in milliseconds
*/
/**************************************************************************/
uint32_t Adafruit_ADS1X15::conversionTimeMs() {
  uint32_t rate = (m_dataRate & ADS1X15_REG_CONFIG_RATE_MASK) >> 5;
  if (m_bitShift == 4) {
    switch (rate) {
    case 0:
      return 8;
    case 1:
      return 4;
    case 2:
      return 3;
    case 3:
      return 2;
    default:
      return 1;
    }
  }
  switch (rate) {
  case 0:
    return 125;
  case 1:
    return 63;
  case 2:
    return 32;
  case 3:
    return 16;
  case 4:
    return 8;
  case 5:
    return 4;
  case 6:
    return 3;
  default:
    return 2;
  }
}

/**************************************************************************/
/*!
    @brief  Waits for the conversion to complete with a bounded timeout.

    @return True if the conversion completed, false on timeout or I2C error
*/
/**************************************************************************/
bool Adafruit_ADS1X15::waitForConversion() {
  uint32_t ms = conversionTimeMs();
  if (ms > 1) {
    delay(ms - 1);
  }
  uint32_t start = millis();
  while (!conversionComplete()) {
    if (m_error || (millis() - start) >= ADS1X15_CONVERSION_TIMEOUT_MS) {
      m_error = true;
      return false;
    }
    yield();
  }
  return true;
}

/**************************************************************************/
/*!
    @brief  Starts a single-shot conversion with the comparator disabled and
            returns its result.

    @param mux mux field value

    @return the ADC reading, or ADS1X15_READ_ERROR on failure
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC(uint16_t mux) {
  m_error = false;
  uint16_t config = ADS1X15_REG_CONFIG_CQUE_NONE |
                    ADS1X15_REG_CONFIG_CLAT_NONLAT |
                    ADS1X15_REG_CONFIG_CPOL_ACTVLOW |
                    ADS1X15_REG_CONFIG_CMODE_TRAD |
                    ADS1X15_REG_CONFIG_MODE_SINGLE |
                    ADS1X15_REG_CONFIG_OS_SINGLE | mux | m_gain | m_dataRate;
  if (!writeRegister(ADS1X15_REG_POINTER_CONFIG, config)) {
    return ADS1X15_READ_ERROR;
  }
  if (!waitForConversion()) {
    return ADS1X15_READ_ERROR;
  }
  return getLastConversionResults();
}

/**************************************************************************/
/*!
    @brief  Writes 16-bits to the specified destination register

    @param reg register address to write to
    @param value value to write to register

    @return True if successful, otherwise false
*/
/**************************************************************************/
bool Adafruit_ADS1X15::writeRegister(uint8_t reg, uint16_t value) {
  uint8_t buf[3] = {reg, (uint8_t)(value >> 8), (uint8_t)(value & 0xFF)};
  if (!m_i2c_dev.write(buf, 3)) {
    m_error = true;
    return false;
  }
  return true;
}

/**************************************************************************/
/*!
    @brief  Read 16-bits from the specified destination register

    @param reg register address to read from
    @param value pointer to store the 16 bit register value

    @return True if successful, otherwise false
*/
/**************************************************************************/
bool Adafruit_ADS1X15::readRegister(uint8_t reg, uint16_t *value) {
  uint8_t buf[2] = {0, 0};
  if (!m_i2c_dev.write_then_read(&reg, 1, buf, 2)) {
    m_error = true;
    return false;
  }
  *value = ((uint16_t)buf[0] << 8) | buf[1];
  return true;
}
