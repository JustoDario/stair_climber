// Status LEDs of Calleja: green (GPIO27), red (GPIO22) and blue (GPIO5) show what the robot is doing and, above
// all, what is wrong, so that it can be debugged without a screen. The meaning of each combination is the table
// in the README; the decision itself is in status_leds_logic.hpp (unit tested).
//
// It only shows. What is checked comes from robot_supervisor (/diagnostics) and what the robot is doing from
// the state topic of the controller (docs/estado_robot/README.md). It never commands the robot.
// The start/stop button (GPIO17) is not handled here yet.
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "diagnostic_msgs/msg/diagnostic_array.hpp"
#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"
#include "stair_climber_leds/led_output.hpp"
#include "stair_climber_leds/status_leds_logic.hpp"

namespace stair_climber_leds
{

namespace
{
using Clock = std::chrono::steady_clock;

double since(const std::optional<Clock::time_point> & t)
{
  if (!t) {return 1e9;}
  return std::chrono::duration<double>(Clock::now() - *t).count();
}

struct Check
{
  Level level{Level::kMissing};
  std::string ip;  // "ip" value (calleja/wifi, calleja/tailscale)
  std::string state;     // "estado" value (calleja/robot)
  bool building{false};  // "compilando" value (calleja/actividad)
  bool ap{false};        // "ap" value (calleja/wifi): rescue network Calleja-AP up
};
}  // namespace

class StatusLeds : public rclcpp::Node
{
public:
  StatusLeds()
  : Node("status_leds"), start_(Clock::now())
  {
    const auto chip = declare_parameter<std::string>("gpio_chip", "gpiochip0");
    const int green = declare_parameter<int>("green_gpio", 27);
    const int red = declare_parameter<int>("red_gpio", 22);
    const int blue = declare_parameter<int>("blue_gpio", 5);
    diag_timeout_ = declare_parameter<double>("diagnostics_timeout_s", 3.0);
    supervisor_grace_ = declare_parameter<double>("supervisor_grace_s", 10.0);
    manual_timeout_ = declare_parameter<double>("manual_motion_timeout_s", 1.0);
    const auto cmd_vel_topic = declare_parameter<std::string>("cmd_vel_topic", "/cmd_vel");
    const auto state_topics = declare_parameter<std::vector<std::string>>(
      "controller_state_topics",
      {"/calleja/behavior_state", "/stairclimber_vision/state", "/stairclimber_simple/state"});

    try {
      if (green >= 0) {green_ = std::make_unique<LedOutput>(chip, green, "status_leds");}
      if (red >= 0) {red_ = std::make_unique<LedOutput>(chip, red, "status_leds");}
      if (blue >= 0) {blue_ = std::make_unique<LedOutput>(chip, blue, "status_leds");}
    } catch (const std::exception & e) {
      RCLCPP_FATAL(
        get_logger(),
        "%s (pin in use, e.g. by front_distance_monitor leds:=true of stair_climber_sensors, or no permission on /dev/%s)",
        e.what(), chip.c_str());
      throw;
    }

    diag_sub_ = create_subscription<diagnostic_msgs::msg::DiagnosticArray>(
      "/diagnostics", 10, std::bind(&StatusLeds::on_diagnostics, this, std::placeholders::_1));
    cmd_sub_ = create_subscription<geometry_msgs::msg::Twist>(
      cmd_vel_topic, 10, [this](geometry_msgs::msg::Twist::ConstSharedPtr m) {
        if (m->linear.x != 0.0 || m->linear.y != 0.0 || m->angular.z != 0.0) {last_motion_ = Clock::now();}
      });
    for (const auto & topic : state_topics) {
      state_subs_.push_back(
        create_subscription<std_msgs::msg::String>(
          topic, rclcpp::QoS(1).reliable().transient_local(),
          [this, topic](std_msgs::msg::String::ConstSharedPtr m) {
            controller_topic_ = topic;
            controller_state_ = m->data;
          }));
    }

    check_timer_ = create_wall_timer(std::chrono::milliseconds(250), std::bind(&StatusLeds::check, this));
    // 50 ms: enough for the 4 Hz blink (0.125 s phases); 20 ms cost 5-12 % of a Pi core
    led_timer_ = create_wall_timer(std::chrono::milliseconds(50), std::bind(&StatusLeds::update_leds, this));
    RCLCPP_INFO(get_logger(), "LEDs green %d, red %d, blue %d. Waiting for robot_supervisor (/diagnostics)",
      green, red, blue);
  }

private:
  double t() const {return std::chrono::duration<double>(Clock::now() - start_).count();}

  void on_diagnostics(diagnostic_msgs::msg::DiagnosticArray::ConstSharedPtr msg)
  {
    last_diag_ = Clock::now();
    for (const auto & s : msg->status) {
      Check c;
      c.level = static_cast<Level>(s.level);
      for (const auto & kv : s.values) {
        if (kv.key == "ip" && kv.value != "-") {c.ip = kv.value;}
        if (kv.key == "estado") {c.state = kv.value;}
        if (kv.key == "compilando") {c.building = kv.value == "si";}
        if (kv.key == "ap") {c.ap = kv.value == "si";}
      }
      checks_[s.name] = c;
    }
  }

  Level level(const std::string & name) const
  {
    const auto it = checks_.find("calleja/" + name);
    return it == checks_.end() ? Level::kMissing : it->second.level;
  }

  bool connected(const std::string & name) const
  {
    const auto it = checks_.find("calleja/" + name);
    return it != checks_.end() && !it->second.ip.empty();
  }

  void check()
  {
    StatusInputs in;
    in.supervisor_ok = since(last_diag_) < diag_timeout_;
    in.supervisor_grace = t() < supervisor_grace_;
    if (!in.supervisor_ok) {checks_.clear();}
    in.sonar = level("sonar");
    in.servos = level("servos");
    in.locomotion = level("locomocion");
    in.camera = level("camara");
    in.wifi_connected = connected("wifi");
    in.tailscale_connected = connected("tailscale");
    const auto wifi = checks_.find("calleja/wifi");
    in.rescue_ap = wifi != checks_.end() && wifi->second.ap;
    const Level power = level("alimentacion"), temp = level("temperatura");
    in.power = power == Level::kMissing ? Level::kOk : power;
    in.temperature = temp == Level::kMissing ? Level::kOk : temp;
    for (const char * n : {"cpu", "memoria", "disco", "nodos", "errores_ros", "vision"}) {
      in.other_warning = in.other_warning || bad(level(n));
    }

    // A controller that stopped publishing (node closed) no longer counts, even if its last state was latched.
    if (!controller_topic_.empty() && count_publishers(controller_topic_) == 0) {
      controller_topic_.clear();
      controller_state_.clear();
    }
    in.controller_state = controller_state_;
    in.manual_motion = since(last_motion_) < manual_timeout_;
    const auto robot = checks_.find("calleja/robot");
    if (robot != checks_.end()) {
      const auto & st = robot->second.state;
      in.robot = st == "caido" ? Robot::kFailed : st == "parado" ? Robot::kStopped : Robot::kRunning;
    }
    const auto act = checks_.find("calleja/actividad");
    in.building = act != checks_.end() && act->second.building;

    frame_ = decide(in);
    const std::string key = frame_.id + "|" + frame_.what + "|" + std::to_string(frame_.warning);
    if (key != last_key_) {
      last_key_ = key;
      static const char * kWarn[] = {"", " + AVISO 1 bajo voltaje", " + AVISO 2 temperatura",
        " + AVISO 3 en marcha sin camara", " + AVISO 4 del supervisor (mira /robot_status)"};
      RCLCPP_INFO(get_logger(), "[%s] %s%s", frame_.id.c_str(), frame_.what.c_str(), kWarn[frame_.warning]);
    }
  }

  void update_leds()
  {
    const double now = t();
    const LedLevels l = now < kLampTestS ? lamp_test(now) : levels(frame_, now);
    if (green_) {green_->set(l.green);}
    if (red_) {red_->set(l.red);}
    if (blue_) {blue_->set(l.blue);}
  }

  const Clock::time_point start_;
  double diag_timeout_, supervisor_grace_, manual_timeout_;
  std::unique_ptr<LedOutput> green_, red_, blue_;

  std::optional<Clock::time_point> last_diag_, last_motion_;
  std::map<std::string, Check> checks_;
  std::string controller_topic_, controller_state_;
  Frame frame_;
  std::string last_key_;

  rclcpp::Subscription<diagnostic_msgs::msg::DiagnosticArray>::SharedPtr diag_sub_;
  rclcpp::Subscription<geometry_msgs::msg::Twist>::SharedPtr cmd_sub_;
  std::vector<rclcpp::Subscription<std_msgs::msg::String>::SharedPtr> state_subs_;
  rclcpp::TimerBase::SharedPtr check_timer_, led_timer_;
};

}  // namespace stair_climber_leds

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  int ret = 0;
  try {
    rclcpp::spin(std::make_shared<stair_climber_leds::StatusLeds>());
  } catch (const std::exception &) {
    ret = 1;
  }
  rclcpp::shutdown();
  return ret;
}
