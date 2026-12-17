// Servo post-calibration: maths and file of the measured servo ranges (config/servo_ranges.yaml of
// stair_climber_description). Header-only, without Qt or ROS, so it can be tested on its own.
//
// A servo is a straight line pulse(angle) through its two measured mechanical ends (pulse_a, angle_a) and
// (pulse_b, angle_b); trim shifts it: the servo moves as if the command were q + trim. The xacro
// (urdf/ros2_control.urdf.xacro) turns the same line into the lsrc_hardware parameters; servo_range_test.cpp checks
// that both agree.

#ifndef STAIR_CLIMBER_BRINGUP__SERVO_RANGE_HPP_
#define STAIR_CLIMBER_BRINGUP__SERVO_RANGE_HPP_

#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace stair_climber_bringup
{

// Hard pulse limits of pulse_mode (same as urdf/ros2_control.urdf.xacro) and the "release" command.
constexpr double kPulseMinUs = 300.0;
constexpr double kPulseMaxUs = 2700.0;
constexpr double kPulseCenterUs = 1500.0;
constexpr double kReleaseCommand = 0.0;  // < 100 in pulse_mode: the output is turned off (servo limp)

// Measured range of one servo (one entry of servo_ranges.yaml).
struct ServoRange
{
  bool calibrated{false};
  double pulse_a{0.0}, angle_a{0.0};  // end reached with low pulses
  double pulse_b{0.0}, angle_b{0.0};  // end reached with high pulses
  double center{0.0};                 // angle that matches 1500 us (linearity check)
  double trim{0.0};

  bool valid() const {return calibrated && pulse_a != pulse_b && angle_a != angle_b;}
  double lower() const {return std::min(angle_a, angle_b) - trim;}  // URDF joint limits
  double upper() const {return std::max(angle_a, angle_b) - trim;}
  double us_per_rad() const {return (pulse_b - pulse_a) / (angle_b - angle_a);}

  // Pulse that puts the joint at q (clamped to the measured ends, like lsrc_hardware).
  double pulse(double q) const
  {
    const double p = pulse_a + (q + trim - angle_a) * us_per_rad();
    return std::clamp(p, std::min(pulse_a, pulse_b), std::max(pulse_a, pulse_b));
  }
  // Joint angle reached with pulse p (inverse of pulse()).
  double angle(double p) const {return angle_a + (p - pulse_a) / us_per_rad() - trim;}
  // Angle that the straight line predicts for 1500 us minus the one measured: how far from linear the servo is.
  double center_error() const {return angle(kPulseCenterUs) + trim - center;}
};

// Mapping of the mount calibration (servos.yaml, lsrc_hardware): a = q + offset (inverted: range - a), clamped to
// [0, range]; pulse = min + a / range * (max - min). Used for the joints without a measured range.
struct MountMap
{
  double min_us{500}, max_us{2500}, range{M_PI}, offset{0.0};
  bool inverted{false};

  double pulse(double q) const
  {
    double a = q + offset;
    if (inverted) {a = range - a;}
    a = std::clamp(a, 0.0, range);
    return min_us + a / range * (max_us - min_us);
  }
  double angle(double p) const
  {
    double a = (p - min_us) / (max_us - min_us) * range;
    if (inverted) {a = range - a;}
    return a - offset;
  }
};

// Moves a pulse towards its target at a limited speed (us/s): the servo never jumps, except on purpose
// (emergency stop).
inline double ramp(double current, double target, double max_us_per_s, double dt)
{
  const double step = max_us_per_s * dt;
  return current + std::clamp(target - current, -step, step);
}

inline std::map<std::string, ServoRange> load_servo_ranges(const std::string & file)
{
  std::map<std::string, ServoRange> out;
  const YAML::Node joints = YAML::LoadFile(file)["joints"];
  for (const auto & kv : joints) {
    const YAML::Node j = kv.second;
    ServoRange r;
    r.calibrated = j["calibrated"].as<bool>(false);
    r.pulse_a = j["pulse_a_us"].as<double>(0.0);
    r.angle_a = j["angle_a_rad"].as<double>(0.0);
    r.pulse_b = j["pulse_b_us"].as<double>(0.0);
    r.angle_b = j["angle_b_rad"].as<double>(0.0);
    r.center = j["center_rad"].as<double>(0.0);
    r.trim = j["trim_rad"].as<double>(0.0);
    out[kv.first.as<std::string>()] = r;
  }
  return out;
}

// Writes servo_ranges.yaml keeping the comment header of the existing file (everything before calibration_date).
// A symlink (colcon --symlink-install) is followed, so the file of the source tree is the one written.
inline void save_servo_ranges(
  const std::string & path, const std::vector<std::string> & order,
  const std::map<std::string, ServoRange> & ranges, const std::string & date)
{
  const std::string file = std::filesystem::exists(path) ? std::filesystem::canonical(path).string() : path;
  std::string header;
  {
    std::ifstream in(file);
    for (std::string line; std::getline(in, line); ) {
      if (line.rfind("calibration_date:", 0) == 0) {break;}
      header += line + "\n";
    }
  }
  std::ostringstream o;
  o << header << "calibration_date: '" << date << "'\njoints:\n";
  char buf[320];
  for (const auto & name : order) {
    const ServoRange & r = ranges.at(name);
    std::snprintf(buf, sizeof(buf),
      "  %s: {calibrated: %s, pulse_a_us: %.0f, angle_a_rad: %.4f, pulse_b_us: %.0f, angle_b_rad: %.4f, "
      "center_rad: %.4f, trim_rad: %.4f}\n",
      name.c_str(), r.calibrated ? "true" : "false", r.pulse_a, r.angle_a, r.pulse_b, r.angle_b, r.center, r.trim);
    o << buf;
  }
  const std::string tmp = file + ".tmp";
  {
    std::ofstream out(tmp);
    if (!out) {throw std::runtime_error("cannot write " + tmp);}
    out << o.str();
  }
  if (std::rename(tmp.c_str(), file.c_str()) != 0) {throw std::runtime_error("cannot replace " + file);}
}

}  // namespace stair_climber_bringup

#endif  // STAIR_CLIMBER_BRINGUP__SERVO_RANGE_HPP_
