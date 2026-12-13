// Bench check of the HC-SR04 wiring without ROS: prints one reading every 100 ms.
// Usage: hc_sr04_probe [trig_gpio=23] [echo_gpio=24] [gpio_chip=gpiochip0]
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <thread>

#include "stair_climber_sensors/gpio.hpp"
#include "stair_climber_sensors/hc_sr04_math.hpp"

int main(int argc, char ** argv)
{
  using stair_climber_sensors::HcSr04Gpio;
  const unsigned trig = argc > 1 ? std::atoi(argv[1]) : 23;
  const unsigned echo = argc > 2 ? std::atoi(argv[2]) : 24;
  const std::string chip = argc > 3 ? argv[3] : "gpiochip0";
  constexpr double kSpeedOfSound = 343.0;  // m/s at about 20 C

  try {
    HcSr04Gpio sensor(chip, trig, echo, "hc_sr04_probe");
    std::printf("HC-SR04 on %s, TRIG GPIO%u, ECHO GPIO%u. Ctrl+C to stop.\n", chip.c_str(), trig, echo);
    while (true) {
      const auto m = sensor.measure(30000000);  // 30 ms, a bit more than 4 m
      switch (m.status) {
        case HcSr04Gpio::Measurement::Status::kOk:
          std::printf(
            "echo %6ld us  ->  %6.1f cm\n", static_cast<long>(m.echo_ns / 1000),
            100.0 * stair_climber_sensors::echo_ns_to_distance(m.echo_ns, kSpeedOfSound));
          break;
        case HcSr04Gpio::Measurement::Status::kNoEchoEnd:
          std::printf("out of range (nothing within ~4 m)\n");
          break;
        case HcSr04Gpio::Measurement::Status::kNoEchoStart:
          std::printf("NO ECHO: check VCC (5 V), GND, TRIG and the ECHO divider\n");
          break;
      }
      std::fflush(stdout);
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  } catch (const std::exception & e) {
    std::fprintf(stderr, "Error: %s\n", e.what());
    return 1;
  }
}
