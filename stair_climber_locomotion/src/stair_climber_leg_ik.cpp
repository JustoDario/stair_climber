// Leg inverse kinematics of Calleja (stair_climber) for legged_servo_robot_control.
//
// Each leg: hip (rotates the leg plane around the body x axis), femur and tibia (both rotate in the leg
// plane). The geometry parameters (config/stair_climber_locomotion.yaml, `ik.<leg>.*`) were measured on
// the URDF with forward kinematics; the foot is the tip of the tibia mesh.
//
// Angle convention of the URDF (convention A): every joint is the servo angle in [0, pi] and mirrored joints
// follow q_right = pi - q_left. Hip pi/2 = leg in the sagittal plane.

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "lsrc_mov_control/leg_ik.hpp"

namespace stair_climber_locomotion
{

class StairClimberLegIK : public lsrc_mov_control::LegIK
{
public:
  void initialize(rclcpp::Node & node, const lsrc_mov_control::RobotConfig & robot) override
  {
    for (const auto & leg : robot.legs) {
      const std::string p = "ik." + leg.name + ".";
      Geometry g;
      g.lateral_mm = node.declare_parameter(p + "lateral_offset_mm", 0.0);
      const auto pivot = node.declare_parameter<std::vector<double>>(p + "femur_pivot_mm", {0.0, 0.0});
      if (pivot.size() != 2) {
        throw std::runtime_error(p + "femur_pivot_mm must be [x, z]");
      }
      g.pivot_x = pivot[0];
      g.pivot_z = pivot[1];
      g.femur_mm = node.declare_parameter(p + "femur_length_mm", 116.0);
      g.tibia_mm = node.declare_parameter(p + "tibia_length_mm", 115.0);
      g.femur_zero = node.declare_parameter(p + "femur_zero_rad", 0.0);
      g.femur_sign = node.declare_parameter(p + "femur_sign", 1.0);
      g.tibia_zero = node.declare_parameter(p + "tibia_zero_rad", 0.0);
      g.tibia_sign = node.declare_parameter(p + "tibia_sign", 1.0);
      g.hip_sign = node.declare_parameter(p + "hip_sign", -1.0);
      g.knee_sign = node.declare_parameter(p + "knee_sign", 1.0);
      if (leg.joints.size() != 3) {
        throw std::runtime_error("StairClimberLegIK needs 3 joints per leg (hip, femur, tibia)");
      }
      geometry_[leg.name] = g;
    }
  }

  bool solve(
    const lsrc_mov_control::LegConfig & leg, double x, double y, double z,
    std::vector<double> & joints) override
  {
    const Geometry & g = geometry_.at(leg.name);

    // 1. Hip: rotate the foot around x until it lies on the leg plane (y = lateral offset, foot below).
    const double r = std::hypot(y, z);
    if (r < std::abs(g.lateral_mm)) {
      return false;
    }
    const double gamma = -std::acos(g.lateral_mm / r) - std::atan2(z, y);
    const double c = std::cos(gamma), s = std::sin(gamma);
    const double plane_z = y * s + z * c;

    // 2. Femur and tibia: planar two-link chain from the femur pivot to the foot.
    const double u = x - g.pivot_x;
    const double w = plane_z - g.pivot_z;
    double cos_knee = (u * u + w * w - g.femur_mm * g.femur_mm - g.tibia_mm * g.tibia_mm) /
      (2.0 * g.femur_mm * g.tibia_mm);
    if (std::abs(cos_knee) > 1.0 + 1e-6) {
      return false;
    }
    cos_knee = std::clamp(cos_knee, -1.0, 1.0);
    const double knee = g.knee_sign * std::acos(cos_knee);
    const double femur_dir = std::atan2(w, u) -
      std::atan2(g.tibia_mm * std::sin(knee), g.femur_mm + g.tibia_mm * std::cos(knee));

    joints[0] = wrap(M_PI / 2.0 - g.hip_sign * gamma);
    joints[1] = wrap((femur_dir - g.femur_zero) * g.femur_sign);
    joints[2] = wrap((knee - g.tibia_zero) * g.tibia_sign);
    return true;
  }

private:
  struct Geometry
  {
    double lateral_mm, pivot_x, pivot_z, femur_mm, tibia_mm;
    double femur_zero, femur_sign, tibia_zero, tibia_sign, hip_sign, knee_sign;
  };

  // Servo joints live in [0, pi]: wrap into [-pi/2, 3pi/2) so the translator clamps to the nearest limit.
  static double wrap(double a)
  {
    a = std::fmod(a + M_PI / 2.0, 2.0 * M_PI);
    if (a < 0.0) {a += 2.0 * M_PI;}
    return a - M_PI / 2.0;
  }

  std::map<std::string, Geometry> geometry_;
};

}  // namespace stair_climber_locomotion

#include "pluginlib/class_list_macros.hpp"
PLUGINLIB_EXPORT_CLASS(stair_climber_locomotion::StairClimberLegIK, lsrc_mov_control::LegIK)
