// Reads /front_distance (sensor_msgs/Range) and shows it: in the log and, optionally, with two LEDs.
// It is a separate node on purpose: it works the same with the real sensor (hc_sr04_node) and with the
// simulated one (task 7), and it is the minimal example of how the orchestrator (task 8) should read the
// topic, including the timeout when the sensor stops publishing.
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "stair_climber_sensors/gpio.hpp"

namespace stair_climber_sensors
{

class FrontDistanceMonitor : public rclcpp::Node
{
public:
  FrontDistanceMonitor()
  : Node("front_distance_monitor")
  {
    near_distance_ = declare_parameter<double>("near_distance", 0.20);
    timeout_ = declare_parameter<double>("timeout", 0.5);
    print_period_ = declare_parameter<double>("print_period", 0.5);
    const auto chip = declare_parameter<std::string>("gpio_chip", "gpiochip0");
    const int led_near = declare_parameter<int>("led_near_gpio", -1);
    const int led_far = declare_parameter<int>("led_far_gpio", -1);

    try {
      if (led_near >= 0) {
        led_near_ = std::make_unique<GpioOutput>(chip, led_near, "front_distance_led");
      }
      if (led_far >= 0) {
        led_far_ = std::make_unique<GpioOutput>(chip, led_far, "front_distance_led");
      }
    } catch (const std::exception & e) {
      RCLCPP_FATAL(get_logger(), "%s (LED pins in use or no permission on /dev/%s)", e.what(), chip.c_str());
      throw;
    }

    sub_ = create_subscription<sensor_msgs::msg::Range>(
      "front_distance", 10,
      std::bind(&FrontDistanceMonitor::on_range, this, std::placeholders::_1));
    timer_ = create_wall_timer(
      std::chrono::milliseconds(100), std::bind(&FrontDistanceMonitor::on_timer, this));
    RCLCPP_INFO(
      get_logger(), "Listening on %s: near < %.0f cm, timeout %.1f s, LEDs %s",
      sub_->get_topic_name(), near_distance_ * 100.0, timeout_,
      (led_near_ || led_far_) ? "on" : "off");
  }

private:
  void on_range(const sensor_msgs::msg::Range::SharedPtr msg)
  {
    last_range_ = msg->range;
    last_stamp_ = now();
  }

  void on_timer()
  {
    const auto t = now();
    const bool fresh = last_stamp_ && (t - *last_stamp_).seconds() < timeout_;
    ++ticks_;

    if (!fresh) {
      // No data: sensor node down, sensor fault or wrong topic. The red LED blinks.
      set_leds(ticks_ % 4 < 2, false);
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 2000, "No data on %s for more than %.1f s", sub_->get_topic_name(), timeout_);
      return;
    }

    const bool near = last_range_ < near_distance_;  // -inf (too close) counts as near
    set_leds(near, !near);

    if ((t - last_print_).seconds() >= print_period_) {
      last_print_ = t;
      if (std::isinf(last_range_) && last_range_ > 0) {
        RCLCPP_INFO(get_logger(), "nothing in front (+inf)");
      } else if (std::isinf(last_range_)) {
        RCLCPP_INFO(get_logger(), "too close (-inf, under min_range)  [NEAR]");
      } else {
        RCLCPP_INFO(get_logger(), "%6.1f cm%s", last_range_ * 100.0, near ? "  [NEAR]" : "");
      }
    }
  }

  void set_leds(bool near, bool far)
  {
    if (led_near_) {led_near_->set(near);}
    if (led_far_) {led_far_->set(far);}
  }

  double near_distance_;
  double timeout_;
  double print_period_;
  std::unique_ptr<GpioOutput> led_near_;
  std::unique_ptr<GpioOutput> led_far_;
  double last_range_{0.0};
  std::optional<rclcpp::Time> last_stamp_;
  rclcpp::Time last_print_{0, 0, RCL_ROS_TIME};
  unsigned ticks_{0};
  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr sub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace stair_climber_sensors

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  int ret = 0;
  try {
    rclcpp::spin(std::make_shared<stair_climber_sensors::FrontDistanceMonitor>());
  } catch (const std::exception &) {
    ret = 1;
  }
  rclcpp::shutdown();
  return ret;
}
