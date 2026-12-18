// robot_supervisor: watches the general state of Calleja and says it in one place.
//
// When it runs, the Pi is on and ROS works. Every second it checks the sensors and the servos (topics that have
// to keep arriving), the locomotion, the network, the health of the Pi (voltage, temperature, CPU, memory, disk)
// and ROS itself (nodes that disappear, ERROR/FATAL messages in /rosout), and publishes:
//   /diagnostics   diagnostic_msgs/DiagnosticArray, 1 Hz, one status per check ("calleja/<check>")
//   /robot_status  std_msgs/String (transient local), one line, only when it changes ("OK", "ERROR: ...")
// With run_dir (/run/calleja, the service calleja-status on the Pi) it runs always, from boot: what is required
// comes from the `calleja` launcher (is calleja-robot running, with which args, did it fail, is it compiling).
// Without run_dir, from the require_* parameters (started by hand after robot.launch.py).
// It writes every change in the log too. It only reads: it never commands the robot.
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/statvfs.h>

#include <cctype>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "diagnostic_msgs/msg/diagnostic_array.hpp"
#include "rcl_interfaces/msg/log.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "std_msgs/msg/float64.hpp"
#include "std_msgs/msg/string.hpp"
#include "stair_climber_supervisor/checks.hpp"

namespace stair_climber_supervisor
{

namespace
{
using Clock = std::chrono::steady_clock;

double since(const std::optional<Clock::time_point> & t)
{
  if (!t) {return 1e9;}
  return std::chrono::duration<double>(Clock::now() - *t).count();
}

std::string read_file(const std::string & path)
{
  std::ifstream f(path);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

std::string read_first_line(const std::string & path)
{
  std::ifstream f(path);
  std::string line;
  std::getline(f, line);
  return line;
}

// IPv4 address of the interface, or "" if it has none.
std::string ipv4_of(const std::string & iface)
{
  ifaddrs * list = nullptr;
  if (getifaddrs(&list) != 0) {return "";}
  std::string ip;
  for (ifaddrs * a = list; a; a = a->ifa_next) {
    if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && iface == a->ifa_name) {
      char buf[INET_ADDRSTRLEN];
      const auto * sin = reinterpret_cast<const sockaddr_in *>(a->ifa_addr);
      if (inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf))) {ip = buf;}
      break;
    }
  }
  freeifaddrs(list);
  return ip;
}

// in0_lcrit_alarm of the hwmon called "rpi_volt" (1 while the Pi is under-voltage). Empty if there is none.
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

class RobotSupervisor : public rclcpp::Node
{
public:
  RobotSupervisor()
  : Node("robot_supervisor"), start_(Clock::now())
  {
    need_sonar_ = declare_parameter<bool>("require_sonar", true);
    need_servos_ = declare_parameter<bool>("require_servos", true);
    need_locomotion_ = declare_parameter<bool>("require_locomotion", true);
    need_camera_ = declare_parameter<bool>("require_camera", true);
    sonar_timeout_ = declare_parameter<double>("sonar_timeout_s", 0.5);
    joints_timeout_ = declare_parameter<double>("joint_states_timeout_s", 1.0);
    camera_timeout_ = declare_parameter<double>("camera_timeout_s", 2.0);
    vision_timeout_ = declare_parameter<double>("vision_timeout_s", 1.0);
    startup_timeout_ = declare_parameter<double>("startup_timeout_s", 60.0);
    hot_c_ = declare_parameter<double>("hot_temperature_c", 80.0);
    max_load_ = declare_parameter<double>("max_load", 4.0);
    min_mem_mb_ = declare_parameter<double>("min_free_memory_mb", 100.0);
    min_disk_mb_ = declare_parameter<double>("min_free_disk_mb", 500.0);
    weak_wifi_dbm_ = declare_parameter<double>("weak_wifi_dbm", -75.0);
    node_lost_hold_ = declare_parameter<double>("node_lost_hold_s", 60.0);
    ros_error_hold_ = declare_parameter<double>("ros_error_hold_s", 30.0);
    wifi_iface_ = declare_parameter<std::string>("wifi_interface", "wlan0");
    rescue_ap_file_ = declare_parameter<std::string>("rescue_ap_file", "/run/calleja-ap/activa");
    tailscale_iface_ = declare_parameter<std::string>("tailscale_interface", "tailscale0");
    emote_action_ = declare_parameter<std::string>("emote_action", "/stair_climber/execute_emote");
    cmd_vel_topic_ = declare_parameter<std::string>("cmd_vel_topic", "/cmd_vel");
    run_dir_ = declare_parameter<std::string>("run_dir", "");
    units_dir_ = declare_parameter<std::string>("units_dir", "/sys/fs/cgroup/system.slice");
    ignore_prefixes_ = declare_parameter<std::vector<std::string>>(
      "ignore_node_prefixes", {"spawner", "_ros2cli", "launch_ros", "transform_listener_impl"});

    auto stamp = [](std::optional<Clock::time_point> & t) {t = Clock::now();};
    range_sub_ = create_subscription<sensor_msgs::msg::Range>(
      "/front_distance", rclcpp::SensorDataQoS(),
      [this, stamp](sensor_msgs::msg::Range::ConstSharedPtr) {stamp(last_range_);});
    // /joint_states comes at 100 Hz and only its arrival matters: generic (serialized) subscription,
    // so the message is never deserialized (21-27 % of a Pi core before, measured 2026-12-18).
    joints_sub_ = create_generic_subscription(
      "/joint_states", "sensor_msgs/msg/JointState", rclcpp::QoS(1),
      [this, stamp](std::shared_ptr<const rclcpp::SerializedMessage>) {stamp(last_joints_);});
    // camera_info comes with every image and is tiny (the images would cost the Pi a copy of every frame).
    camera_sub_ = create_generic_subscription(
      "/camera/camera_info", "sensor_msgs/msg/CameraInfo", rclcpp::SensorDataQoS(),
      [this, stamp](std::shared_ptr<const rclcpp::SerializedMessage>) {stamp(last_camera_);});
    vision_sub_ = create_subscription<std_msgs::msg::Float64>(
      "/vision/stairs/angle", 10, [this, stamp](std_msgs::msg::Float64::ConstSharedPtr) {stamp(last_vision_);});
    rosout_sub_ = create_subscription<rcl_interfaces::msg::Log>(
      "/rosout", rclcpp::QoS(100).reliable(), [this](rcl_interfaces::msg::Log::ConstSharedPtr m) {
        if (m->level >= rcl_interfaces::msg::Log::ERROR && m->name != get_name()) {
          ros_errors_.push_back({Clock::now(), "[" + m->name + "] " + m->msg});
          while (ros_errors_.size() > 20) {ros_errors_.pop_front();}
        }
      });

    diag_pub_ = create_publisher<diagnostic_msgs::msg::DiagnosticArray>("/diagnostics", 10);
    status_pub_ = create_publisher<std_msgs::msg::String>("/robot_status", rclcpp::QoS(1).transient_local());

    undervoltage_file_ = find_undervoltage_file();
    timer_ = create_wall_timer(std::chrono::seconds(1), [this] {check();});
    if (!run_dir_.empty()) {
      need_sonar_ = need_servos_ = need_locomotion_ = need_camera_ = false;
      RCLCPP_INFO(get_logger(), "Pi encendida, supervisor en marcha. Modo del robot: %s", run_dir_.c_str());
    } else {
      RCLCPP_INFO(
        get_logger(), "Pi encendida, supervisor en marcha. Requeridos: sonar %s, servos %s, locomocion %s, camara %s",
        need_sonar_ ? "si" : "no", need_servos_ ? "si" : "no", need_locomotion_ ? "si" : "no",
        need_camera_ ? "si" : "no");
    }
  }

private:
  double t() const {return std::chrono::duration<double>(Clock::now() - start_).count();}

  bool unit_active(const std::string & unit) const
  {
    return std::filesystem::exists(units_dir_ + "/" + unit + ".service");
  }

  // Robot state from the files of the `calleja` launcher. Changes what is required, and restarts the startup grace
  // when the robot starts. A robot that was stopped on purpose does not leave "lost nodes" behind.
  void update_robot_state()
  {
    const bool active = unit_active("calleja-robot");
    const bool stopping = std::filesystem::exists(run_dir_ + "/robot.stopping");
    robot_args_ = read_first_line(run_dir_ + "/robot.args");
    failed_reason_ = std::filesystem::exists(run_dir_ + "/robot.failed") ?
      read_first_line(run_dir_ + "/robot.failed") : "";
    if (failed_reason_.empty() && std::filesystem::exists(run_dir_ + "/robot.failed")) {failed_reason_ = "?";}
    if (active != robot_active_) {
      robot_active_ = active;
      if (active) {
        const auto r = requirements_from_args(robot_args_);
        need_sonar_ = r.sonar;
        need_servos_ = r.servos;
        need_locomotion_ = r.locomotion;
        need_camera_ = r.camera;
        start_ = Clock::now();
        ready_once_ = false;
        RCLCPP_INFO(
          get_logger(), "Robot arrancado (%s: '%s'). Requeridos: sonar %s, servos %s, locomocion %s, camara %s",
          robot_mode(robot_args_).c_str(), robot_args_.c_str(), need_sonar_ ? "si" : "no",
          need_servos_ ? "si" : "no", need_locomotion_ ? "si" : "no", need_camera_ ? "si" : "no");
      } else {
        need_sonar_ = need_servos_ = need_locomotion_ = need_camera_ = false;
        RCLCPP_INFO(get_logger(), "Robot parado");
      }
    }
    if (stopping || (!active && failed_reason_.empty())) {
      known_nodes_.clear();
      lost_nodes_.clear();
    }
  }

  Item robot()
  {
    Item it{"robot", kOk, "", {}};
    if (robot_active_) {
      it.message = "en marcha (" + robot_mode(robot_args_) + (robot_args_.empty() ? "" : ": " + robot_args_) + ")";
      it.values = {{"estado", "en_marcha"}, {"modo", robot_mode(robot_args_)}, {"args", robot_args_}};
    } else if (!failed_reason_.empty()) {
      it.level = kError;
      it.message = "se ha caido (" + failed_reason_ + "): calleja logs; 'calleja stop' borra el aviso";
      it.values = {{"estado", "caido"}, {"motivo", failed_reason_}};
    } else {
      it.message = "parado";
      it.values = {{"estado", "parado"}};
    }
    return it;
  }

  Item activity()
  {
    const bool build = unit_active("calleja-build"), bag = unit_active("calleja-bag");
    Item it{"actividad", kOk, "", {{"compilando", build ? "si" : "no"}, {"grabando", bag ? "si" : "no"}}};
    if (build) {
      it.message = "compilando: " + read_first_line(run_dir_ + "/build.what");
    } else if (bag) {
      it.message = "grabando un rosbag";
    } else {
      it.message = "nada";
    }
    return it;
  }

  void check()
  {
    std::vector<Item> items;
    if (!run_dir_.empty()) {
      update_robot_state();
      items.push_back(robot());
      items.push_back(activity());
    }
    const bool startup = !ready_once_ && t() < startup_timeout_;

    // Robot: topics that have to keep arriving.
    items.push_back(freshness("sonar", "/front_distance", need_sonar_, since(last_range_), sonar_timeout_, startup));
    items.push_back(
      freshness("servos", "/joint_states", need_servos_, since(last_joints_), joints_timeout_, startup));
    if (items.back().level != kOk && !std::filesystem::exists("/dev/i2c-1")) {
      items.back().message += " (no existe /dev/i2c-1: I2C sin activar)";
    }
    items.push_back(locomotion(startup));
    items.push_back(
      freshness("camara", "/camera/camera_info", need_camera_, since(last_camera_), camera_timeout_, startup));
    items.push_back(vision());

    bool robot_ok = true;
    for (const auto & it : items) {robot_ok = robot_ok && it.level == kOk;}
    if (robot_ok) {ready_once_ = true;}

    // Network and Pi.
    items.push_back(wifi());
    items.push_back(tailscale());
    // power(): disabled (Justo, 2026-12-17), see the README
    items.push_back(temperature());
    items.push_back(cpu());
    items.push_back(memory());
    items.push_back(disk());
    // ROS.
    items.push_back(nodes());
    items.push_back(ros_errors());

    publish(items);
  }

  Item locomotion(bool startup)
  {
    Item it{"locomocion", kOk, "", {}};
    if (!need_locomotion_) {
      it.message = "no requerido";
      return it;
    }
    const bool sub = count_subscribers(cmd_vel_topic_) > 0;
    const bool action = get_service_names_and_types().count(emote_action_ + "/_action/send_goal") > 0;
    it.values = {{"cmd_vel_suscrito", sub ? "si" : "no"}, {"accion_emotes", action ? "si" : "no"}};
    if (sub && action) {
      it.message = "gateo y emotes OK";
    } else {
      it.level = startup ? kStale : kError;
      it.message = std::string(startup ? "esperando " : "") +
        (!sub ? "nadie escucha " + cmd_vel_topic_ : "no existe la accion " + emote_action_);
    }
    return it;
  }

  // The vision node is started together with the manager: no publisher is not a fault.
  Item vision()
  {
    Item it{"vision", kOk, "", {}};
    if (!need_camera_) {
      it.message = "no requerido";
    } else if (count_publishers("/vision/stairs/angle") == 0) {
      it.message = "no lanzada (arranca con el manager)";
    } else if (since(last_vision_) < vision_timeout_) {
      it.message = "/vision/stairs/angle OK";
    } else {
      it.level = kWarn;
      it.message = "lanzada pero sin /vision/stairs/angle desde hace " + fmt(since(last_vision_)) + " s";
    }
    return it;
  }

  Item wifi()
  {
    Item it{"wifi", kOk, "", {}};
    const bool up = read_first_line("/sys/class/net/" + wifi_iface_ + "/operstate") == "up";
    const auto ip = ipv4_of(wifi_iface_);
    const auto dbm = wifi_signal_dbm(read_file("/proc/net/wireless"), wifi_iface_);
    // Red de rescate Calleja-AP (calleja-ap la marca con este fichero): la Pi es el punto de acceso, no hay señal
    // que medir y se entra por 10.42.0.1. LED azul en latido (L20/L21).
    const std::string ap_mode = read_first_line(rescue_ap_file_);
    it.values = {{"ip", ip.empty() ? "-" : ip}, {"senal_dbm", dbm ? fmt(*dbm, 0) : "-"},
      {"ap", ap_mode.empty() ? "no" : "si"}};
    if (!ap_mode.empty()) {
      it.message = "red de rescate Calleja-AP (" + ap_mode + "): ssh root@10.42.0.1";
    } else if (!up || ip.empty()) {
      it.level = kWarn;
      it.message = "sin Wi-Fi: no se puede entrar por SSH (journalctl -u calleja-netwatch)";
    } else if (dbm && *dbm < weak_wifi_dbm_) {
      it.level = kWarn;
      it.message = "Wi-Fi debil (" + fmt(*dbm, 0) + " dBm)";
    } else {
      it.message = "conectado, " + ip;
    }
    return it;
  }

  Item tailscale()
  {
    Item it{"tailscale", kOk, "", {}};
    const auto ip = ipv4_of(tailscale_iface_);
    it.values = {{"ip", ip.empty() ? "-" : ip}};
    if (ip.empty()) {
      it.level = kWarn;
      it.message = "Tailscale caido: solo se entra desde la misma red (tailscale status)";
    } else {
      it.message = "conectado, " + ip;
    }
    return it;
  }

  Item power()
  {
    Item it{"alimentacion", kOk, "", {}};
    if (undervoltage_file_.empty()) {
      it.message = "sin sensor de tension (no hay hwmon rpi_volt)";
    } else if (read_first_line(undervoltage_file_) == "1") {
      it.level = kWarn;
      it.message = "bajo voltaje en la Pi: bateria baja o convertidor 5 V flojo";
    } else {
      it.message = "tension de la Pi OK";
    }
    return it;
  }

  Item temperature()
  {
    Item it{"temperatura", kOk, "", {}};
    const auto raw = read_first_line("/sys/class/thermal/thermal_zone0/temp");
    if (raw.empty()) {
      it.message = "sin sensor";
      return it;
    }
    const double c = std::atof(raw.c_str()) / 1000.0;
    it.values = {{"cpu_c", fmt(c)}};
    it.level = c > hot_c_ ? kWarn : kOk;
    it.message = "CPU a " + fmt(c) + " C" + (c > hot_c_ ? ": la Pi baja la velocidad" : "");
    return it;
  }

  Item cpu()
  {
    Item it{"cpu", kOk, "", {}};
    const auto l = load1(read_first_line("/proc/loadavg"));
    it.values = {{"carga_1min", l ? fmt(*l, 2) : "-"}};
    if (l && *l > max_load_) {
      it.level = kWarn;
      it.message = "carga " + fmt(*l, 2) + " (> " + fmt(max_load_) + "): la Pi no da abasto";
    } else {
      it.message = "carga " + (l ? fmt(*l, 2) : std::string("?"));
    }
    return it;
  }

  Item memory()
  {
    Item it{"memoria", kOk, "", {}};
    const auto kb = mem_available_kb(read_file("/proc/meminfo"));
    const double mb = kb ? *kb / 1024.0 : -1.0;
    it.values = {{"libre_mb", kb ? fmt(mb, 0) : "-"}};
    if (kb && mb < min_mem_mb_) {
      it.level = kWarn;
      it.message = "solo " + fmt(mb, 0) + " MB libres";
    } else {
      it.message = kb ? fmt(mb, 0) + " MB libres" : "?";
    }
    return it;
  }

  Item disk()
  {
    Item it{"disco", kOk, "", {}};
    struct statvfs s;
    if (statvfs("/", &s) != 0) {
      it.message = "?";
      return it;
    }
    const double mb = static_cast<double>(s.f_bavail) * s.f_frsize / (1024.0 * 1024.0);
    it.values = {{"libre_mb", fmt(mb, 0)}};
    it.level = mb < min_disk_mb_ ? kWarn : kOk;
    it.message = fmt(mb, 0) + " MB libres en /" + (mb < min_disk_mb_ ? ": la SD se llena" : "");
    return it;
  }

  // A node that was running and is not anymore (crashed or closed). Shown for node_lost_hold_s.
  Item nodes()
  {
    std::set<std::string> now_nodes;
    for (const auto & n : get_node_names()) {
      if (!ignored_node(n, ignore_prefixes_)) {now_nodes.insert(n);}
    }
    for (const auto & n : known_nodes_) {
      if (!now_nodes.count(n)) {
        lost_nodes_[n] = Clock::now();
        RCLCPP_WARN(get_logger(), "El nodo %s ha desaparecido (se ha cerrado o ha fallado)", n.c_str());
      }
    }
    for (const auto & n : now_nodes) {lost_nodes_.erase(n);}  // came back
    known_nodes_ = now_nodes;

    std::string lost;
    for (auto i = lost_nodes_.begin(); i != lost_nodes_.end(); ) {
      if (since(i->second) > node_lost_hold_) {
        i = lost_nodes_.erase(i);
      } else {
        lost += (lost.empty() ? "" : ", ") + i->first;
        ++i;
      }
    }
    Item it{"nodos", kOk, "", {{"en_marcha", std::to_string(now_nodes.size())}}};
    if (!lost.empty()) {
      it.level = kWarn;
      it.message = "han desaparecido: " + lost;
    } else {
      it.message = std::to_string(now_nodes.size()) + " nodos en marcha";
    }
    return it;
  }

  Item ros_errors()
  {
    while (!ros_errors_.empty() && since(ros_errors_.front().first) > ros_error_hold_) {ros_errors_.pop_front();}
    Item it{"errores_ros", kOk, "", {{"ultimos_s", fmt(ros_error_hold_, 0)}}};
    if (ros_errors_.empty()) {
      it.message = "sin errores en /rosout";
    } else {
      it.level = kWarn;
      it.message = std::to_string(ros_errors_.size()) + " error(es); ultimo: " + ros_errors_.back().second;
    }
    return it;
  }

  void publish(const std::vector<Item> & items)
  {
    diagnostic_msgs::msg::DiagnosticArray arr;
    arr.header.stamp = now();
    for (const auto & it : items) {
      diagnostic_msgs::msg::DiagnosticStatus s;
      s.level = it.level;
      s.name = "calleja/" + it.name;
      s.hardware_id = "calleja";
      s.message = it.message;
      for (const auto & [k, v] : it.values) {
        diagnostic_msgs::msg::KeyValue kv;
        kv.key = k;
        kv.value = v;
        s.values.push_back(kv);
      }
      arr.status.push_back(s);

      // Log each change of level of each check.
      const auto prev = last_level_.find(it.name);
      if (prev == last_level_.end() || prev->second != it.level) {
        const char * fmt_s = "[%s] %s";
        if (it.level == kError) {
          RCLCPP_ERROR(get_logger(), fmt_s, it.name.c_str(), it.message.c_str());
        } else if (it.level == kWarn) {
          RCLCPP_WARN(get_logger(), fmt_s, it.name.c_str(), it.message.c_str());
        } else if (prev != last_level_.end() || it.level == kStale) {
          RCLCPP_INFO(get_logger(), fmt_s, it.name.c_str(), it.message.c_str());
        }
        last_level_[it.name] = it.level;
      }
    }
    diag_pub_->publish(arr);

    // Only when it really changes: numbers that move every second ("desde hace 3.2 s", dBm) do not count.
    const auto line = summary(items);
    std::string key;
    for (char c : line) {
      if (!std::isdigit(static_cast<unsigned char>(c))) {key += c;}
    }
    if (key != last_summary_) {
      last_summary_ = key;
      std_msgs::msg::String msg;
      msg.data = line;
      status_pub_->publish(msg);
      RCLCPP_INFO(get_logger(), "Estado: %s", line.c_str());
    }
  }

  Clock::time_point start_;
  bool need_sonar_, need_servos_, need_locomotion_, need_camera_;
  double sonar_timeout_, joints_timeout_, camera_timeout_, vision_timeout_, startup_timeout_;
  double hot_c_, max_load_, min_mem_mb_, min_disk_mb_, weak_wifi_dbm_, node_lost_hold_, ros_error_hold_;
  std::string wifi_iface_, rescue_ap_file_, tailscale_iface_, emote_action_, cmd_vel_topic_, undervoltage_file_;
  std::string run_dir_, units_dir_, robot_args_, failed_reason_;
  bool robot_active_{false};
  std::vector<std::string> ignore_prefixes_;

  std::optional<Clock::time_point> last_range_, last_joints_, last_camera_, last_vision_;
  std::deque<std::pair<Clock::time_point, std::string>> ros_errors_;
  std::set<std::string> known_nodes_;
  std::map<std::string, Clock::time_point> lost_nodes_;
  std::map<std::string, uint8_t> last_level_;
  std::string last_summary_;
  bool ready_once_{false};

  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr range_sub_;
  rclcpp::GenericSubscription::SharedPtr joints_sub_;
  rclcpp::GenericSubscription::SharedPtr camera_sub_;
  rclcpp::Subscription<std_msgs::msg::Float64>::SharedPtr vision_sub_;
  rclcpp::Subscription<rcl_interfaces::msg::Log>::SharedPtr rosout_sub_;
  rclcpp::Publisher<diagnostic_msgs::msg::DiagnosticArray>::SharedPtr diag_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr status_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace stair_climber_supervisor

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<stair_climber_supervisor::RobotSupervisor>());
  rclcpp::shutdown();
  return 0;
}
