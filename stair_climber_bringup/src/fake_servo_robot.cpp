// fake_servo_robot: a "real robot" to test the servo post-calibration without the robot (servo_post_calibration.launch.py
// fake:=true). It reads the pulses sent to legs_position_controller and turns them into joint angles with a hidden
// "truth" (calibration/fake_robot_truth.yaml): a different pulse-angle line per servo (scale and offset errors, as in
// the real DS3225) and mechanical ends that the servo cannot pass. It publishes /fake_robot/joint_states, drawn in
// RViz as the grey robot; the GUI never sees the truth, so if the calibration recovers it, the procedure works.

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

struct Truth
{
  double pulse_a, angle_a, pulse_b, angle_b;  // the real line
  double stop_lo, stop_hi;                    // mechanical ends (joint angle)
};

class FakeServoRobot : public rclcpp::Node
{
public:
  FakeServoRobot()
  : Node("fake_servo_robot")
  {
    const auto file = declare_parameter<std::string>("truth_file", "");
    joints_ = declare_parameter<std::vector<std::string>>("joints", std::vector<std::string>{});
    const YAML::Node t = YAML::LoadFile(file)["joints"];
    for (const auto & j : joints_) {
      const YAML::Node n = t[j];
      truth_[j] = {n["pulse_a_us"].as<double>(), n["angle_a_rad"].as<double>(), n["pulse_b_us"].as<double>(),
        n["angle_b_rad"].as<double>(), n["stop_lo_rad"].as<double>(), n["stop_hi_rad"].as<double>()};
    }
    q_.assign(joints_.size(), 0.0);
    for (size_t i = 0; i < joints_.size(); ++i) {q_[i] = angle(joints_[i], 1500.0);}
    pub_ = create_publisher<sensor_msgs::msg::JointState>("/fake_robot/joint_states", 10);
    sub_ = create_subscription<std_msgs::msg::Float64MultiArray>("/legs_position_controller/commands", 10,
        [this](const std_msgs::msg::Float64MultiArray & m) {
          for (size_t i = 0; i < std::min(m.data.size(), q_.size()); ++i) {
            if (m.data[i] >= 100.0) {q_[i] = angle(joints_[i], std::clamp(m.data[i], 300.0, 2700.0));}
          }  // < 100: released, the joint stays where it is
        });
    timer_ = create_wall_timer(std::chrono::milliseconds(50), [this]() {
          sensor_msgs::msg::JointState js;
          js.header.stamp = now();
          js.name = joints_;
          js.position = q_;
          pub_->publish(js);
        });
  }

private:
  double angle(const std::string & j, double pulse) const
  {
    const Truth & t = truth_.at(j);
    const double q = t.angle_a + (pulse - t.pulse_a) * (t.angle_b - t.angle_a) / (t.pulse_b - t.pulse_a);
    return std::clamp(q, t.stop_lo, t.stop_hi);
  }

  std::vector<std::string> joints_;
  std::map<std::string, Truth> truth_;
  std::vector<double> q_;
  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr pub_;
  rclcpp::Subscription<std_msgs::msg::Float64MultiArray>::SharedPtr sub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<FakeServoRobot>());
  rclcpp::shutdown();
  return 0;
}
