// calleja_pca9685_slave: Arduino Mega 2560 as a serial slave that drives the PCA9685 of Calleja.
//
// Used to mount and calibrate the servos from the laptop when the Raspberry Pi is not available:
//   laptop (servo_calibration GUI, servo_calibration_arduino.launch.py) --USB serial--> Mega --I2C--> PCA9685 --> servos
//
// The PCA9685 register sequence and the pulse -> counts conversion are the same as lsrc_hardware (the driver used on
// the Raspberry): 25 MHz nominal oscillator, prescale = round(25e6 / (4096 * f) - 1), off = round(us / period * 4096).
// So the offsets calibrated with this slave give the same pulses on the Raspberry (same PCA9685 board).
//
// Wiring (Mega -> PCA9685): 5V -> VCC, GND -> GND, pin 20 -> SDA, pin 21 -> SCL. Servo power goes to the V+ terminal
// of the PCA9685 from a 5-6 V supply (UBEC), never from the Mega. See docs/cableado/arduino_mega_calibration.pdf.
//
// Serial protocol: 115200 baud, one ASCII command per line ('\n'):
//   P            ping            -> "OK <pca_ok>"   (pca_ok = 1 if the PCA9685 answers on I2C; retries the init)
//   S <ch> <us>  pulse of channel ch (0-15) in microseconds; 0 = output off (servo limp). No reply unless error.
//   X            all outputs off (every servo limp)
// On boot it prints "BOOT calleja_pca9685_slave 2" before touching the I2C bus (so a stuck bus can be told apart from
// a board without this sketch), then "READY calleja_pca9685_slave 2 <pca_ok>", and leaves every output off: no servo
// moves until the laptop sends a command. The I2C bus has a timeout (the AVR Wire library would otherwise hang forever
// with SDA/SCL connected to an unpowered PCA9685 or miswired): on timeout it prints an ERR line.

#include <Wire.h>

const uint8_t PCA_ADDR = 0x40;        // default address (no A0-A5 jumpers), as in servos.yaml
const float PWM_HZ = 50.0;            // as pwm_frequency_hz in servos.yaml
const float OSC_HZ = 25000000.0;      // nominal PCA9685 oscillator (datasheet), as lsrc_hardware

const uint8_t MODE1 = 0x00, MODE2 = 0x01, PRESCALE = 0xFE, LED0_ON_L = 0x06, ALL_LED_ON_L = 0xFA;
const uint8_t RESTART = 0x80, SLEEP = 0x10, ALLCALL = 0x01, OUTDRV = 0x04;

bool pca_ok = false;
char line[48];
uint8_t len = 0;

bool write_reg(uint8_t reg, uint8_t value)
{
  Wire.beginTransmission(PCA_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

uint8_t read_reg(uint8_t reg)
{
  Wire.beginTransmission(PCA_ADDR);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom(PCA_ADDR, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0;
}

void all_off()
{
  for (uint8_t r = 0; r < 4; ++r) {write_reg(ALL_LED_ON_L + r, 0);}
}

// Same sequence as lsrc_hardware::Pca9685 (constructor + set_frequency)
bool init_pca()
{
  Wire.beginTransmission(PCA_ADDR);
  if (Wire.endTransmission() != 0) {return false;}
  all_off();
  write_reg(MODE2, OUTDRV);
  write_reg(MODE1, ALLCALL);
  delay(5);
  write_reg(MODE1, read_reg(MODE1) & ~SLEEP);
  delay(5);
  const int prescale = (int)lround(OSC_HZ / (4096.0 * PWM_HZ) - 1.0);
  const uint8_t old = read_reg(MODE1);
  write_reg(MODE1, (old & 0x7F) | SLEEP);
  write_reg(PRESCALE, (uint8_t)constrain(prescale, 3, 255));
  write_reg(MODE1, old);
  delay(5);
  return write_reg(MODE1, old | RESTART);
}

bool set_pulse_us(uint8_t ch, float us)
{
  const float period_us = 1e6 / PWM_HZ;
  const uint16_t off = (uint16_t)constrain(lround(us / period_us * 4096.0), 0L, 4095L);
  const uint8_t base = LED0_ON_L + 4 * ch;
  bool ok = write_reg(base, 0);
  ok = write_reg(base + 1, 0) && ok;
  ok = write_reg(base + 2, off & 0xFF) && ok;
  return write_reg(base + 3, off >> 8) && ok;
}

// Report (once) that the I2C bus timed out: SDA/SCL held low or no pull-ups
void check_bus()
{
  if (Wire.getWireTimeoutFlag()) {
    Wire.clearWireTimeoutFlag();
    Serial.println(F("ERR I2C bus timeout: check PCA9685 VCC (5V) and GND, and SDA (pin 20) / SCL (pin 21)"));
  }
}

void handle(char * cmd)
{
  if (cmd[0] == 'P') {
    if (!pca_ok) {pca_ok = init_pca(); check_bus();}   // retry if the PCA9685 was connected later
    Serial.print(F("OK "));
    Serial.println(pca_ok ? 1 : 0);
  } else if (cmd[0] == 'X') {
    all_off();
  } else if (cmd[0] == 'S') {
    long ch = -1;
    float us = -1;
    char * p = cmd + 1;
    ch = strtol(p, &p, 10);
    us = strtod(p, &p);
    if (ch < 0 || ch > 15 || us < 0 || us > 3000) {
      Serial.print(F("ERR bad command: "));
      Serial.println(cmd);
      return;
    }
    if (!pca_ok || !set_pulse_us((uint8_t)ch, us)) {
      pca_ok = false;
      Serial.println(F("ERR PCA9685 does not answer on I2C (address 0x40, pins 20 SDA / 21 SCL)"));
    }
  } else if (cmd[0] != '\0') {
    Serial.print(F("ERR unknown command: "));
    Serial.println(cmd);
  }
}

void setup()
{
  Serial.begin(115200);
  Serial.println(F("BOOT calleja_pca9685_slave 2"));
  Wire.begin();
  Wire.setWireTimeout(5000, true);   // 5 ms, reset the TWI on timeout instead of hanging
  Wire.setClock(400000);   // fast mode (PCA9685: up to 1 MHz): keeps up with 115200 baud
  pca_ok = init_pca();
  check_bus();
  Serial.print(F("READY calleja_pca9685_slave 2 "));
  Serial.println(pca_ok ? 1 : 0);
}

void loop()
{
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n' || c == '\r') {
      line[len] = '\0';
      handle(line);
      len = 0;
    } else if (len < sizeof(line) - 1) {
      line[len++] = c;
    }
  }
}
