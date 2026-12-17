// Pure helpers of robot_supervisor (no ROS), so that they can be unit tested: how each check becomes a
// diagnostic level and message, the one-line summary, and the parsers of the /proc files.
#ifndef STAIR_CLIMBER_SUPERVISOR__CHECKS_HPP_
#define STAIR_CLIMBER_SUPERVISOR__CHECKS_HPP_

#include <cstdint>
#include <cstdio>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace stair_climber_supervisor
{

// Same values as diagnostic_msgs/msg/DiagnosticStatus.
constexpr uint8_t kOk = 0;
constexpr uint8_t kWarn = 1;
constexpr uint8_t kError = 2;
constexpr uint8_t kStale = 3;  // used here for "still starting: waiting for it"

struct Item
{
  std::string name;     // without the "calleja/" prefix, e.g. "sonar"
  uint8_t level{kOk};
  std::string message;  // in Spanish, for the log and /robot_status
  std::vector<std::pair<std::string, std::string>> values;
};

inline std::string fmt(double v, int decimals = 1)
{
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.*f", decimals, v);
  return buf;
}

// A topic that has to keep arriving. age_s: seconds since the last message (>= 1e8: never).
inline Item freshness(
  const std::string & name, const std::string & what, bool required, double age_s, double timeout_s,
  bool startup)
{
  Item it{name, kOk, "", {}};
  const bool never = age_s >= 1e8;
  it.values.push_back({"edad_s", never ? "nunca" : fmt(age_s, 2)});
  if (!required) {
    it.message = "no requerido";
  } else if (age_s < timeout_s) {
    it.message = what + " OK";
  } else if (startup) {
    it.level = kStale;
    it.message = "esperando " + what;
  } else {
    it.level = kError;
    it.message = never ? "nunca ha llegado " + what : "sin " + what + " desde hace " + fmt(age_s) + " s";
  }
  return it;
}

inline bool is_problem(uint8_t level) {return level != kOk;}

// One line: "OK", or "ARRANCANDO: sonar, servos | ERROR: sonar (msg) | AVISO: wifi (msg)".
inline std::string summary(const std::vector<Item> & items)
{
  std::string stale, error, warn;
  auto add = [](std::string & s, const std::string & text) {s += (s.empty() ? "" : "; ") + text;};
  for (const auto & it : items) {
    if (it.level == kStale) {add(stale, it.name);}
    if (it.level == kError) {add(error, it.name + " (" + it.message + ")");}
    if (it.level == kWarn) {add(warn, it.name + " (" + it.message + ")");}
  }
  std::string out;
  auto part = [&out](const char * label, const std::string & s) {
      if (!s.empty()) {out += (out.empty() ? "" : " | ") + std::string(label) + ": " + s;}
    };
  part("ARRANCANDO", stale);
  part("ERROR", error);
  part("AVISO", warn);
  return out.empty() ? "OK" : out;
}

// Worst level of the list (STALE counts between WARN and ERROR).
inline uint8_t worst(const std::vector<Item> & items)
{
  auto rank = [](uint8_t l) {return l == kError ? 3 : l == kStale ? 2 : l == kWarn ? 1 : 0;};
  uint8_t w = kOk;
  for (const auto & it : items) {
    if (rank(it.level) > rank(w)) {w = it.level;}
  }
  return w;
}

// "MemAvailable:     123456 kB" in /proc/meminfo.
inline std::optional<long> mem_available_kb(const std::string & meminfo)
{
  std::istringstream in(meminfo);
  std::string key;
  long value = 0;
  std::string unit;
  while (in >> key >> value) {
    std::getline(in, unit);
    if (key == "MemAvailable:") {return value;}
  }
  return std::nullopt;
}

// First field of /proc/loadavg.
inline std::optional<double> load1(const std::string & loadavg)
{
  std::istringstream in(loadavg);
  double v;
  if (in >> v) {return v;}
  return std::nullopt;
}

// Signal level (dBm) of iface in /proc/net/wireless:
// " wlan0: 0000   54.  -56.  -256        0      0      0      0      0        0"
inline std::optional<double> wifi_signal_dbm(const std::string & wireless, const std::string & iface)
{
  std::istringstream in(wireless);
  std::string line;
  while (std::getline(in, line)) {
    const auto p = line.find(iface + ":");
    if (p == std::string::npos) {continue;}
    std::istringstream f(line.substr(p + iface.size() + 1));
    std::string status, link, level;
    if (f >> status >> link >> level) {
      try {
        return std::stod(level);
      } catch (...) {
        return std::nullopt;
      }
    }
  }
  return std::nullopt;
}

// ---- Mode of the robot, from the files of the `calleja` launcher (run_dir) ----

// What has to be running for a given robot.launch.py command line (the args that `calleja start|tune|climb|calib`
// writes in /run/calleja/robot.args).
struct Requirements
{
  bool sonar{false}, servos{false}, locomotion{false}, camera{false};
};

inline bool has_arg(const std::string & args, const std::string & a)
{
  return (" " + args + " ").find(" " + a + " ") != std::string::npos;
}

// "normal", "tune" (gait tuner), "climb" (climb tuner) or "calib" (servo post-calibration, pulses in us).
inline std::string robot_mode(const std::string & args)
{
  if (has_arg(args, "pulse_mode:=true")) {return "calib";}
  if (has_arg(args, "gait_tuning:=true")) {return "tune";}
  if (has_arg(args, "climb_tuning:=true")) {return "climb";}
  return "normal";
}

inline Requirements requirements_from_args(const std::string & args)
{
  Requirements r;
  r.servos = true;  // joint_states comes with every mode, also with dry_run:=true
  const bool sensors = !has_arg(args, "sensors:=false");
  r.sonar = sensors;
  r.camera = sensors && !has_arg(args, "camera:=false");
  r.locomotion = robot_mode(args) == "normal" && !has_arg(args, "locomotion:=false");
  return r;
}

// Nodes that end on their own and must not count as "lost": spawners, ros2 CLI, launch helpers.
inline bool ignored_node(const std::string & fqn, const std::vector<std::string> & prefixes)
{
  const auto slash = fqn.rfind('/');
  const std::string name = slash == std::string::npos ? fqn : fqn.substr(slash + 1);
  for (const auto & p : prefixes) {
    if (name.rfind(p, 0) == 0) {return true;}
  }
  return false;
}

}  // namespace stair_climber_supervisor

#endif  // STAIR_CLIMBER_SUPERVISOR__CHECKS_HPP_
