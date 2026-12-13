// ROS 2 node for the HC-SR04 ultrasonic sensor: reads it through GPIO and publishes the front
// distance as sensor_msgs/Range (task 5). See README.md for wiring, parameters and tests.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "stair_climber_sensors/gpio.hpp"
#include "stair_climber_sensors/hc_sr04_math.hpp"

namespace stair_climber_sensors
{

class HcSr04Node : public rclcpp::Node
{
public:
  HcSr04Node()
  : Node("hc_sr04")
  {
    const auto chip = declare_parameter<std::string>("gpio_chip", "gpiochip0");
    const int trig = declare_parameter<int>("trig_gpio", 23);
    const int echo = declare_parameter<int>("echo_gpio", 24);
    double rate_hz = declare_parameter<double>("rate_hz", 15.0);
    const int window = declare_parameter<int>("median_window", 5);
    speed_of_sound_ = declare_parameter<double>("speed_of_sound", 343.0);
    msg_.min_range = static_cast<float>(declare_parameter<double>("min_range", 0.02));
    msg_.max_range = static_cast<float>(declare_parameter<double>("max_range", 4.0));
    msg_.field_of_view = static_cast<float>(declare_parameter<double>("field_of_view", 0.2618));
    msg_.header.frame_id = declare_parameter<std::string>("frame_id", "ultrasonic_link");
    msg_.radiation_type = sensor_msgs::msg::Range::ULTRASOUND;

    // >= 60 ms between triggers so that a late echo is not taken for the next one (datasheet).
    if (rate_hz <= 0.0 || rate_hz > kMaxRateHz) {
      RCLCPP_WARN(get_logger(), "rate_hz=%.1f out of (0, %.1f]: using %.1f", rate_hz, kMaxRateHz, kMaxRateHz);
      rate_hz = kMaxRateHz;
    }
    filter_ = std::make_unique<MedianFilter>(static_cast<std::size_t>(std::max(window, 1)));
    // Echo time of max_range (there and back) + 2 ms for the trigger and the 8-cycle burst.
    timeout_ns_ = static_cast<int64_t>(2.0 * msg_.max_range / speed_of_sound_ * 1e9) + 2000000;

    try {
      gpio_ = std::make_unique<HcSr04Gpio>(chip, trig, echo, "hc_sr04");
    } catch (const std::exception & e) {
      RCLCPP_FATAL(
        get_logger(), "%s. Check the pins, that no other program uses them (gpioinfo) and the "
        "permissions of /dev/%s (README, section 'Permisos').", e.what(), chip.c_str());
      throw;
    }

    pub_ = create_publisher<sensor_msgs::msg::Range>("front_distance", 10);
    timer_ = create_wall_timer(
      std::chrono::duration<double>(1.0 / rate_hz), std::bind(&HcSr04Node::on_timer, this));
    RCLCPP_INFO(
      get_logger(), "HC-SR04 on %s: TRIG GPIO%d, ECHO GPIO%d, %.1f Hz, median of %d -> %s",
      chip.c_str(), trig, echo, rate_hz, window, pub_->get_topic_name());
  }

private:
  static constexpr double kMaxRateHz = 1.0 / 0.060;

  void on_timer()
  {
    const auto m = gpio_->measure(timeout_ns_);
    double sample;
    if (m.status == HcSr04Gpio::Measurement::Status::kNoEchoStart) {
      // Sensor fault: publish nothing, so that whoever uses the topic notices it with a timeout
      // instead of receiving made-up data.
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 2000,
        "No echo from the HC-SR04: check VCC (5 V), GND, TRIG and the ECHO divider");
      return;
    } else if (m.status == HcSr04Gpio::Measurement::Status::kNoEchoEnd) {
      sample = std::numeric_limits<double>::infinity();
    } else {
      sample = to_range_value(
        echo_ns_to_distance(m.echo_ns, speed_of_sound_), msg_.min_range, msg_.max_range);
    }

    msg_.range = static_cast<float>(filter_->add(sample));
    msg_.header.stamp = now();
    pub_->publish(msg_);
  }

  std::unique_ptr<HcSr04Gpio> gpio_;
  std::unique_ptr<MedianFilter> filter_;
  double speed_of_sound_;
  int64_t timeout_ns_;
  sensor_msgs::msg::Range msg_;
  rclcpp::Publisher<sensor_msgs::msg::Range>::SharedPtr pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace stair_climber_sensors

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  int ret = 0;
  try {
    rclcpp::spin(std::make_shared<stair_climber_sensors::HcSr04Node>());
  } catch (const std::exception &) {
    ret = 1;  // already logged by the node
  }
  rclcpp::shutdown();
  return ret;
}
