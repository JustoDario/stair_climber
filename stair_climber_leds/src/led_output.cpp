#include "stair_climber_leds/led_output.hpp"

#include <gpiod.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

namespace stair_climber_leds
{

LedOutput::LedOutput(const std::string & chip, unsigned int offset, const std::string & consumer)
{
  chip_ = gpiod_chip_open_lookup(chip.c_str());
  if (!chip_) {
    throw std::runtime_error("cannot open GPIO chip '" + chip + "': " + std::strerror(errno));
  }
  line_ = gpiod_chip_get_line(chip_, offset);
  if (!line_ || gpiod_line_request_output(line_, consumer.c_str(), 0) < 0) {
    const std::string why = std::strerror(errno);
    gpiod_chip_close(chip_);
    throw std::runtime_error("cannot request output line " + std::to_string(offset) + ": " + why);
  }
}

LedOutput::~LedOutput()
{
  gpiod_line_set_value(line_, 0);
  gpiod_chip_close(chip_);  // also releases the line
}

void LedOutput::set(bool on)
{
  if (on != on_) {  // the node updates every 20 ms: only touch the line when it changes
    gpiod_line_set_value(line_, on ? 1 : 0);
    on_ = on;
  }
}

}  // namespace stair_climber_leds
