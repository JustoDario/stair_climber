// One LED on a GPIO line of the Pi, through the Linux GPIO character device with libgpiod v1 (the version in
// Ubuntu 24.04). Off when created and when destroyed, so the LEDs go off when the node closes.
#ifndef STAIR_CLIMBER_LEDS__LED_OUTPUT_HPP_
#define STAIR_CLIMBER_LEDS__LED_OUTPUT_HPP_

#include <string>

struct gpiod_chip;
struct gpiod_line;

namespace stair_climber_leds
{

class LedOutput
{
public:
  // chip: "gpiochip0" or "/dev/gpiochip0". offset: the BCM number on the Pi.
  // Throws std::runtime_error if the chip or the line cannot be opened (e.g. the pin is used by another node).
  LedOutput(const std::string & chip, unsigned int offset, const std::string & consumer);
  ~LedOutput();
  LedOutput(const LedOutput &) = delete;
  LedOutput & operator=(const LedOutput &) = delete;
  void set(bool on);

private:
  gpiod_chip * chip_{nullptr};
  gpiod_line * line_{nullptr};
  bool on_{false};
};

}  // namespace stair_climber_leds

#endif  // STAIR_CLIMBER_LEDS__LED_OUTPUT_HPP_
