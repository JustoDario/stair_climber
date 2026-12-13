#include "stair_climber_sensors/gpio.hpp"

#include <gpiod.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <thread>

namespace stair_climber_sensors
{

namespace
{
int64_t to_ns(const timespec & ts)
{
  return static_cast<int64_t>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
}

timespec from_ns(int64_t ns)
{
  timespec ts;
  ts.tv_sec = static_cast<time_t>(ns / 1000000000LL);
  ts.tv_nsec = static_cast<long>(ns % 1000000000LL);
  return ts;
}

int64_t now_ns()
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
    std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string err(const std::string & what)
{
  return what + ": " + std::strerror(errno);
}

// Waits for the next edge of the given type until deadline_ns (steady clock). Returns its
// kernel timestamp, or std::nullopt on timeout.
std::optional<int64_t> wait_edge(gpiod_line * line, int type, int64_t deadline_ns)
{
  while (true) {
    const int64_t left = deadline_ns - now_ns();
    if (left <= 0) {
      return std::nullopt;
    }
    const timespec timeout = from_ns(left);
    const int ret = gpiod_line_event_wait(line, &timeout);
    if (ret < 0) {
      throw std::runtime_error(err("gpiod_line_event_wait"));
    }
    if (ret == 0) {
      return std::nullopt;
    }
    gpiod_line_event event;
    if (gpiod_line_event_read(line, &event) < 0) {
      throw std::runtime_error(err("gpiod_line_event_read"));
    }
    if (event.event_type == type) {
      return to_ns(event.ts);
    }
  }
}
gpiod_line * request_output(gpiod_chip * chip, unsigned int offset, const std::string & consumer)
{
  gpiod_line * line = gpiod_chip_get_line(chip, offset);
  if (!line || gpiod_line_request_output(line, consumer.c_str(), 0) < 0) {
    throw std::runtime_error(err("cannot request output line " + std::to_string(offset)));
  }
  return line;
}

gpiod_chip * open_chip(const std::string & chip)
{
  gpiod_chip * c = gpiod_chip_open_lookup(chip.c_str());
  if (!c) {
    throw std::runtime_error(err("cannot open GPIO chip '" + chip + "'"));
  }
  return c;
}
}  // namespace

HcSr04Gpio::HcSr04Gpio(
  const std::string & chip, unsigned int trig, unsigned int echo, const std::string & consumer)
{
  chip_ = open_chip(chip);
  try {
    trig_ = request_output(chip_, trig, consumer);
    echo_ = gpiod_chip_get_line(chip_, echo);
    if (!echo_ || gpiod_line_request_both_edges_events(echo_, consumer.c_str()) < 0) {
      throw std::runtime_error(err("cannot request ECHO line " + std::to_string(echo)));
    }
  } catch (...) {
    gpiod_chip_close(chip_);  // also releases the lines already requested
    throw;
  }
}

HcSr04Gpio::~HcSr04Gpio()
{
  if (trig_) {
    gpiod_line_set_value(trig_, 0);
  }
  gpiod_chip_close(chip_);
}

HcSr04Gpio::Measurement HcSr04Gpio::measure(int64_t timeout_ns)
{
  // Discard edges left over from a previous measurement (e.g. a late echo).
  const timespec zero{0, 0};
  gpiod_line_event stale;
  while (gpiod_line_event_wait(echo_, &zero) > 0) {
    gpiod_line_event_read(echo_, &stale);
  }

  // Trigger: >= 10 us high (datasheet).
  gpiod_line_set_value(trig_, 1);
  std::this_thread::sleep_for(std::chrono::microseconds(10));
  gpiod_line_set_value(trig_, 0);

  const int64_t deadline = now_ns() + timeout_ns;
  const auto rise = wait_edge(echo_, GPIOD_LINE_EVENT_RISING_EDGE, deadline);
  if (!rise) {
    return {Measurement::Status::kNoEchoStart, 0};
  }
  const auto fall = wait_edge(echo_, GPIOD_LINE_EVENT_FALLING_EDGE, deadline);
  if (!fall) {
    return {Measurement::Status::kNoEchoEnd, 0};
  }
  return {Measurement::Status::kOk, *fall - *rise};
}

GpioOutput::GpioOutput(const std::string & chip, unsigned int offset, const std::string & consumer)
{
  chip_ = open_chip(chip);
  try {
    line_ = request_output(chip_, offset, consumer);
  } catch (...) {
    gpiod_chip_close(chip_);
    throw;
  }
}

GpioOutput::~GpioOutput()
{
  gpiod_line_set_value(line_, 0);
  gpiod_chip_close(chip_);
}

void GpioOutput::set(bool on)
{
  gpiod_line_set_value(line_, on ? 1 : 0);
}

}  // namespace stair_climber_sensors
