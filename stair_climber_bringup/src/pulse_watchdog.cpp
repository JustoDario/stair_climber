// pulse_watchdog: runs on the robot (robot.launch.py pulse_mode:=true) between the servo post-calibration GUI and
// legs_position_controller. It forwards the pulses of the GUI (it publishes them at 20 Hz) and, if they stop arriving
// for timeout_s (GUI closed or crashed, Wi-Fi lost), it sends every servo to 1500 us (90 deg) once. This way a servo
// is never left pushing against its mechanical end with nobody watching.
//
//   in:  /servo_post_calibration/pulses  std_msgs/Float64MultiArray, one pulse (us) per joint, controller order
//   out: /legs_position_controller/commands

#include <algorithm>
#include <chrono>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"
#include "stair_climber_bringup/servo_range.hpp"

using std_msgs::msg::Float64MultiArray;
namespace scb = stair_climber_bringup;

class PulseWatchdog : public rclcpp::Node
{
public:
  PulseWatchdog()
  : Node("pulse_watchdog")
  {
    timeout_ = declare_parameter<double>("timeout_s", 1.0);
    n_joints_ = declare_parameter<int>("n_joints", 6);
    pub_ = create_publisher<Float64MultiArray>("/legs_position_controller/commands", 10);
    sub_ = create_subscription<Float64MultiArray>("/servo_post_calibration/pulses", 10,
        [this](const Float64MultiArray & m) {on_pulses(m);});
    timer_ = create_wall_timer(std::chrono::milliseconds(50), [this]() {check();});
    RCLCPP_INFO(get_logger(), "Forwarding /servo_post_calibration/pulses; %.1f s without them -> all servos to "
      "1500 us", timeout_);
  }

private:
  void on_pulses(const Float64MultiArray & m)
  {
    if (static_cast<int>(m.data.size()) != n_joints_) {
      RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), 2000, "Ignoring %zu pulses (expected %d)", m.data.size(),
        n_joints_);
      return;
    }
    Float64MultiArray out;
    for (double p : m.data) {  // the hardware clamps too; here only so the log shows what really goes out
      out.data.push_back(p < 100.0 ? scb::kReleaseCommand : std::clamp(p, scb::kPulseMinUs, scb::kPulseMaxUs));
    }
    pub_->publish(out);
    last_ = now_steady();
    if (tripped_) {RCLCPP_INFO(get_logger(), "GUI back: forwarding pulses again");}
    tripped_ = false;
    seen_ = true;
  }

  void check()
  {
    if (!seen_ || tripped_ || now_steady() - last_ < timeout_) {return;}
    Float64MultiArray out;
    out.data.assign(n_joints_, scb::kPulseCenterUs);
    pub_->publish(out);
    tripped_ = true;
    RCLCPP_WARN(get_logger(), "No pulses from the GUI for %.1f s: every servo to 1500 us", timeout_);
  }

  double now_steady() const
  {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  }

  double timeout_{1.0}, last_{0.0};
  int n_joints_{6};
  bool seen_{false}, tripped_{false};
  rclcpp::Publisher<Float64MultiArray>::SharedPtr pub_;
  rclcpp::Subscription<Float64MultiArray>::SharedPtr sub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<PulseWatchdog>());
  rclcpp::shutdown();
  return 0;
}
