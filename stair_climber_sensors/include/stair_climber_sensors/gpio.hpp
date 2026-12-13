// GPIO access for the sensor nodes. HC-SR04 read through the Linux GPIO character device with libgpiod v1 (the version in Ubuntu 24.04
// and Raspberry Pi OS Bookworm). The echo width is measured with the kernel timestamps of the edge
// events, not with a busy loop, so the reading does not depend on how busy the Pi is.
#ifndef STAIR_CLIMBER_SENSORS__GPIO_HPP_
#define STAIR_CLIMBER_SENSORS__GPIO_HPP_

#include <cstdint>
#include <string>

struct gpiod_chip;
struct gpiod_line;

namespace stair_climber_sensors
{

class HcSr04Gpio
{
public:
  // chip: "gpiochip0" or "/dev/gpiochip0". trig/echo: line offsets (on the Pi, the BCM number).
  // Throws std::runtime_error if the chip or the lines cannot be opened.
  HcSr04Gpio(const std::string & chip, unsigned int trig, unsigned int echo, const std::string & consumer);
  ~HcSr04Gpio();
  HcSr04Gpio(const HcSr04Gpio &) = delete;
  HcSr04Gpio & operator=(const HcSr04Gpio &) = delete;

  struct Measurement
  {
    enum class Status
    {
      kOk,            // echo_ns is valid
      kNoEchoStart,   // ECHO never went high: sensor not powered, wire loose, wrong pin...
      kNoEchoEnd,     // ECHO still high at the timeout: nothing within range
    };
    Status status;
    int64_t echo_ns;
  };

  // Fires one 10 us trigger pulse and measures the width of the ECHO pulse. timeout_ns counts
  // from the trigger: pass the echo time of max_range plus a small margin.
  Measurement measure(int64_t timeout_ns);

private:
  gpiod_chip * chip_{nullptr};
  gpiod_line * trig_{nullptr};
  gpiod_line * echo_{nullptr};
};

// One GPIO output line, e.g. a LED (off when created and when destroyed).
class GpioOutput
{
public:
  // Throws std::runtime_error if the chip or the line cannot be opened.
  GpioOutput(const std::string & chip, unsigned int offset, const std::string & consumer);
  ~GpioOutput();
  GpioOutput(const GpioOutput &) = delete;
  GpioOutput & operator=(const GpioOutput &) = delete;
  void set(bool on);

private:
  gpiod_chip * chip_{nullptr};
  gpiod_line * line_{nullptr};
};

}  // namespace stair_climber_sensors

#endif  // STAIR_CLIMBER_SENSORS__GPIO_HPP_
