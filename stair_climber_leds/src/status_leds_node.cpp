// Status LEDs of Calleja: green (GPIO27), red (GPIO22) and blue (GPIO5) show what the robot is doing and, above
// all, what is wrong, so that it can be debugged without a screen. The meaning of each combination is the table
// in the README ("Nodo status_leds"); the decision itself is in status_leds_logic.hpp (unit tested).
//
// It only reads: topics, the ROS graph and a few files in /sys. It never commands the robot.
// The start/stop button (GPIO17) is not handled here yet.
#include <ifaddrs.h>
#include <netinet/in.h>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "std_msgs/msg/float64.hpp"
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

std::string read_first_line(const std::string & path)
{
  std::ifstream f(path);
  std::string line;
  std::getline(f, line);
  return line;
}

// True if the interface has an IPv4 address (tailscale0 has its 100.x address only when Tailscale is up).
bool has_ipv4(const std::string & iface)
{
  ifaddrs * list = nullptr;
  if (getifaddrs(&list) != 0) {return false;}
  bool found = false;
  for (ifaddrs * a = list; a; a = a->ifa_next) {
    if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && iface == a->ifa_name) {
      found = true;
      break;
    }
  }
  freeifaddrs(list);
  return found;
}

// in0_lcrit_alarm of the hwmon called "rpi_volt": 1 while the Pi is under-voltage. Empty if there is none.
std::string find_undervoltage_file()
{
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const auto & d : fs::directory_iterator("/sys/class/hwmon", ec)) {
    if (read_first_line(d.path().string() + "/name") == "rpi_volt") {
      return d.path().string() + "/in0_lcrit_alarm";
    }
  }
  return "";
}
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
    need_sonar_ = declare_parameter<bool>("require_sonar", true);
    need_servos_ = declare_parameter<bool>("require_servos", true);
    need_locomotion_ = declare_parameter<bool>("require_locomotion", true);
    need_vision_ = declare_parameter<bool>("require_vision", true);
    sonar_timeout_ = declare_parameter<double>("sonar_timeout_s", 0.5);
    joints_timeout_ = declare_parameter<double>("joint_states_timeout_s", 1.0);
    camera_timeout_ = declare_parameter<double>("camera_timeout_s", 2.0);
    vision_timeout_ = declare_parameter<double>("vision_timeout_s", 1.0);
    startup_timeout_ = declare_parameter<double>("startup_timeout_s", 60.0);
    manual_timeout_ = declare_parameter<double>("manual_motion_timeout_s", 1.0);
    hot_mdeg_ = declare_parameter<double>("hot_temperature_c", 80.0) * 1000.0;
    wifi_iface_ = declare_parameter<std::string>("wifi_interface", "wlan0");
    tailscale_iface_ = declare_parameter<std::string>("tailscale_interface", "tailscale0");
    emote_action_ = declare_parameter<std::string>("emote_action", "/stair_climber/execute_emote");
    cmd_vel_topic_ = declare_parameter<std::string>("cmd_vel_topic", "/cmd_vel");
    const auto state_topics = declare_parameter<std::vector<std::string>>(
      "manager_state_topics", {"/stairclimber_vision/state", "/stairclimber_simple/state"});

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

    auto stamp = [](std::optional<Clock::time_point> & t) {t = Clock::now();};
    range_sub_ = create_subscription<sensor_msgs::msg::Range>(
      "/front_distance", rclcpp::SensorDataQoS(),
      [this, stamp](sensor_msgs::msg::Range::ConstSharedPtr) {stamp(last_range_);});
    joints_sub_ = create_subscription<sensor_msgs::msg::JointState>(
      "/joint_states", 10, [this, stamp](sensor_msgs::msg::JointState::ConstSharedPtr) {stamp(last_joints_);});
    // camera_info comes with every image of camera_ros and is tiny: subscribing to the images would cost the Pi
    // a copy of every frame.
    camera_sub_ = create_subscription<sensor_msgs::msg::CameraInfo>(
      "/camera/camera_info", rclcpp::SensorDataQoS(),
      [this, stamp](sensor_msgs::msg::CameraInfo::ConstSharedPtr) {stamp(last_camera_);});
    vision_sub_ = create_subscription<std_msgs::msg::Float64>(
      "/vision/stairs/angle", 10, [this, stamp](std_msgs::msg::Float64::ConstSharedPtr) {stamp(last_vision_);});
    cmd_sub_ = create_subscription<geometry_msgs::msg::Twist>(
      cmd_vel_topic_, 10, [this](geometry_msgs::msg::Twist::ConstSharedPtr m) {
        if (m->linear.x != 0.0 || m->linear.y != 0.0 || m->angular.z != 0.0) {last_motion_ = Clock::now();}
      });
    for (const auto & topic : state_topics) {
      state_subs_.push_back(
        create_subscription<std_msgs::msg::String>(
          topic, rclcpp::QoS(1).reliable().transient_local(),
          [this, topic](std_msgs::msg::String::ConstSharedPtr m) {
            manager_topic_ = topic;
            manager_state_ = m->data;
          }));
    }

    undervoltage_file_ = find_undervoltage_file();
    if (undervoltage_file_.empty()) {
      RCLCPP_WARN(get_logger(), "No rpi_volt hwmon: the under-voltage warning is disabled");
    }

    check_timer_ = create_wall_timer(std::chrono::milliseconds(500), std::bind(&StatusLeds::check, this));
    led_timer_ = create_wall_timer(std::chrono::milliseconds(20), std::bind(&StatusLeds::update_leds, this));
    RCLCPP_INFO(
      get_logger(), "LEDs green %d, red %d, blue %d. Required: sonar %s, servos %s, locomotion %s, vision %s",
      green, red, blue, need_sonar_ ? "yes" : "no", need_servos_ ? "yes" : "no", need_locomotion_ ? "yes" : "no",
      need_vision_ ? "yes" : "no");
  }

private:
  double t() const {return std::chrono::duration<double>(Clock::now() - start_).count();}

  // Slow checks, every 0.5 s: graph, /sys and the decision.
  void check()
  {
    StatusInputs in;
    in.t = t();
    in.need_sonar = need_sonar_;
    in.need_servos = need_servos_;
    in.need_locomotion = need_locomotion_;
    in.need_vision = need_vision_;
    in.sonar_ok = since(last_range_) < sonar_timeout_;
    in.servos_ok = since(last_joints_) < joints_timeout_;
    in.camera_ok = since(last_camera_) < camera_timeout_;
    in.vision_ok = since(last_vision_) < vision_timeout_;
    if (need_locomotion_) {
      in.locomotion_ok = count_subscribers(cmd_vel_topic_) > 0 && action_server_up();
    }

    // A manager that stopped publishing (node closed) no longer counts, even if its last state was latched.
    if (!manager_topic_.empty() && count_publishers(manager_topic_) == 0) {
      manager_topic_.clear();
      manager_state_.clear();
    }
    in.manager_state = manager_state_;
    in.manual_motion = since(last_motion_) < manual_timeout_;

    in.wifi_up = read_first_line("/sys/class/net/" + wifi_iface_ + "/operstate") == "up";
    in.tailscale_up = has_ipv4(tailscale_iface_);
    if (!undervoltage_file_.empty()) {
      in.undervoltage = read_first_line(undervoltage_file_) == "1";
    }
    const auto temp = read_first_line("/sys/class/thermal/thermal_zone0/temp");
    in.hot = !temp.empty() && std::atof(temp.c_str()) > hot_mdeg_;

    if (error_code(in) == 0) {ready_once_ = true;}
    in.startup = !ready_once_ && in.t < startup_timeout_;

    frame_ = decide(in);
    const std::string key = frame_.id + "|" + frame_.what + "|" + std::to_string(frame_.warning);
    if (key != last_key_) {
      last_key_ = key;
      static const char * kWarn[] = {"", " + AVISO bajo voltaje", " + AVISO temperatura", " + AVISO sin vision"};
      RCLCPP_INFO(get_logger(), "[%s] %s%s", frame_.id.c_str(), frame_.what.c_str(), kWarn[frame_.warning]);
    }
  }

  bool action_server_up()
  {
    const auto services = get_service_names_and_types();
    return services.count(emote_action_ + "/_action/send_goal") > 0;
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
  bool need_sonar_, need_servos_, need_locomotion_, need_vision_;
  double sonar_timeout_, joints_timeout_, camera_timeout_, vision_timeout_, startup_timeout_, manual_timeout_;
  double hot_mdeg_;
  std::string wifi_iface_, tailscale_iface_, emote_action_, cmd_vel_topic_, undervoltage_file_;
  std::unique_ptr<LedOutput> green_, red_, blue_;

  std::optional<Clock::time_point> last_range_, last_joints_, last_camera_, last_vision_, last_motion_;
  std::string manager_topic_, manager_state_;
  bool ready_once_{false};
  Frame frame_;
  std::string last_key_;

  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr range_sub_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr joints_sub_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_sub_;
  rclcpp::Subscription<std_msgs::msg::Float64>::SharedPtr vision_sub_;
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
