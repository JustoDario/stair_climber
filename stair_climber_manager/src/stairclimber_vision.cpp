// stairclimber_vision: alternative to stairclimber_simple for test 2 (avoid the obstacle and find the riser) followed by
// test 1 (climb). Same fixed scenario: the robot starts facing the stairs with an obstacle (tube) between it and the
// first riser.
//
// Sensors: /front_distance (HC-SR04) plus the two angles of stair_climber_vision:
//   /vision/obstacle/angle  bearing of the tube axis in base_link (+ = left, NaN = not seen)
//   /vision/stairs/angle    yaw of the stairs normal in base_link (+ = turn left to square up, NaN = not seen)
// The angles are only right with the robot still and in the rest posture configured in the vision node. In Gazebo the
// robot rests in one of two postures with the same joint angles (nose 12.5 deg down or 11.3 deg up), and neither a
// crawl nor a short emote decides which one (checked 2026-12-16). With the wrong one the stairs angle is 15-50 deg
// off. So a second instance of the vision node, configured for the nose-up posture, publishes
// /vision/nose_up/stairs/angle, and the node takes:
//   - the nose-up value if only it is valid, the nose-down value if only it is valid;
//   - if both are valid, the one closer to the heading estimate (near 0 deg both agree; far from it they differ by
//     tens of degrees, much more than the error of the estimate).
// In Gazebo the nose-up instance rarely finds the stairs when the robot is nose down, and when the robot is nose up it
// finds them with < 1.5 deg of error. The tube bearing also depends on the posture (15 deg off once after backing off): both
// instances give a candidate, and the two looks (at the start and after backing off) keep the candidates that agree.
// The node only reads the angles in MEASURE: stop, wait, take the median.
//
// What the camera changes with respect to stairclimber_simple:
//  - the tube position comes from its bearing (+ the sonar range when the tube is in the cone), so the side and the
//    length of the sidestep are computed once, instead of turning 55-110 deg after every stretch to find the tube with
//    the sonar;
//  - the heading comes from the stairs angle, instead of a +-20 deg sweep in front of the riser;
//  - if the tube is far enough to one side, the robot does not go around it at all.
// Without the camera (no vision angles) it degrades to dead reckoning with the sonar; the ALIGN sweep is kept as a
// fallback in front of a riser when the stairs are not seen.
//
// Pose estimate (no odometry): x towards the stairs, y to the left, yaw from x, origin at the start pose. The motion is
// integrated from the commands at the speeds measured in Gazebo; the stairs angle resets the yaw.
//
// States:
//   WAIT_START -> MEASURE(start) -> [BACKOFF -> MEASURE(tube)] -> TURN_AWAY -> SIDESTEP -> FACE_STAIRS
//   -> MEASURE(heading) [-> CORRECT -> MEASURE(heading)] -> APPROACH (on the floor, stops every recheck_distance to
//   MEASURE) -> CLIMB -> ON_TREAD -> MEASURE(heading) [-> CORRECT once | ALIGN_* sonar sweep if the stairs are not
//   seen] -> APPROACH -> CLIMB ... -> DONE
// With straight_after_first_step: CLIMB -> ON_TREAD -> APPROACH (straight) -> CLIMB ... -> DONE.
// Any unexpected situation stops the robot in FAILED (the reason is logged and published on ~/state).

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "geometry_msgs/msg/twist.hpp"
#include "lsrc_interfaces/action/execute_emote.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "std_msgs/msg/float64.hpp"
#include "std_msgs/msg/string.hpp"

using namespace std::chrono_literals;
using ExecuteEmote = lsrc_interfaces::action::ExecuteEmote;

namespace
{
constexpr double kDeg = M_PI / 180.0;

double median(std::vector<double> v)
{
  if (v.empty()) {return std::numeric_limits<double>::quiet_NaN();}
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}
}  // namespace

class StairClimberVision : public rclcpp::Node
{
public:
  enum class State
  {
    WAIT_START, MEASURE, BACKOFF, ON_TREAD, TURN_AWAY, SIDESTEP, FACE_STAIRS, CORRECT, APPROACH, ALIGN_START, ALIGN_SWEEP,
    ALIGN_RETURN, CLIMB_WAIT, CLIMB, DONE, FAILED
  };
  // Why the robot is measuring (what to do with the result).
  enum class Purpose {START, TUBE, HEADING};

  StairClimberVision()
  : Node("stairclimber_vision")
  {
    // See config/stairclimber_vision.yaml for the meaning and origin of each value.
    side_param_ = declare_parameter<std::string>("avoid_side", "auto");
    obstacle_detect_ = declare_parameter<double>("obstacle_detect_distance", 0.30);
    spin_clearance_ = declare_parameter<double>("spin_clearance", 0.31);
    obstacle_radius_ = declare_parameter<double>("obstacle_radius", 0.05);
    centred_ = declare_parameter<double>("centred_tolerance", 0.04);
    obstacle_default_ = declare_parameter<double>("obstacle_default_distance", 0.16);
    half_width_ = declare_parameter<double>("robot_half_width", 0.185);
    margin_ = declare_parameter<double>("lateral_margin", 0.07);
    sensor_x_ = declare_parameter<double>("sensor_x", 0.036);
    sonar_cone_deg_ = declare_parameter<double>("field_of_view_deg", 15.0) / 2.0;
    settle_wait_s_ = declare_parameter<double>("settle_wait_s", 1.0);
    sample_s_ = declare_parameter<double>("sample_s", 1.5);
    min_valid_ = declare_parameter<double>("min_valid_fraction", 0.6);
    heading_tol_ = declare_parameter<double>("heading_tolerance_deg", 3.0);
    max_corrections_ = declare_parameter<int>("max_corrections", 3);
    tread_advance_ = declare_parameter<double>("tread_advance", 0.06);
    tread_stop_ = declare_parameter<double>("tread_stop_distance", 0.12);
    recheck_distance_ = declare_parameter<double>("recheck_distance", 0.10);
    recheck_min_range_ = declare_parameter<double>("recheck_min_range", 0.20);
    align_sweep_ = declare_parameter<double>("align_sweep_deg", 20.0);
    align_tol_ = declare_parameter<double>("align_tolerance", 0.005);
    riser_max_range_ = declare_parameter<double>("riser_max_range", 0.6);
    climb_trigger_ = declare_parameter<double>("climb_trigger_distance", 0.05);
    approach_timeout_ = declare_parameter<double>("approach_timeout_s", 120.0);
    climb_emote_ = declare_parameter<std::string>("climb_emote", "climb_178");
    max_steps_ = declare_parameter<int>("max_steps", 3);
    straight_after_first_ = declare_parameter<bool>("straight_after_first_step", true);
    min_climb_s_ = declare_parameter<double>("min_climb_duration_s", 30.0);
    forward_speed_ = declare_parameter<double>("forward_speed", 0.0105);
    backward_speed_ = declare_parameter<double>("backward_speed", 0.0123);
    spin_rate_ = declare_parameter<double>("spin_rate_dps", 5.0);
    sensor_timeout_ = declare_parameter<double>("sensor_timeout_s", 0.5);
    vision_timeout_ = declare_parameter<double>("vision_timeout_s", 1.0);
    start_delay_ = declare_parameter<double>("start_delay_s", 3.0);
    vision_wait_ = declare_parameter<double>("vision_wait_s", 60.0);
    const auto emote_action = declare_parameter<std::string>("emote_action", "/stair_climber/execute_emote");
    const auto stairs_topic = declare_parameter<std::string>("stairs_angle_topic", "/vision/stairs/angle");
    const auto stairs_up_topic =
      declare_parameter<std::string>("stairs_angle_nose_up_topic", "/vision/nose_up/stairs/angle");
    const auto obstacle_topic = declare_parameter<std::string>("obstacle_angle_topic", "/vision/obstacle/angle");
    const auto obstacle_up_topic =
      declare_parameter<std::string>("obstacle_angle_nose_up_topic", "/vision/nose_up/obstacle/angle");
    tube_match_deg_ = declare_parameter<double>("tube_match_deg", 20.0);
    tube_match_dist_ = declare_parameter<double>("tube_match_distance", 0.04);
    lateral_needed_ = half_width_ + margin_ + obstacle_radius_;

    cmd_pub_ = create_publisher<geometry_msgs::msg::Twist>("cmd_vel", 10);
    state_pub_ = create_publisher<std_msgs::msg::String>("~/state", rclcpp::QoS(1).transient_local());
    range_sub_ = create_subscription<sensor_msgs::msg::Range>(
      "front_distance", 10, [this](const sensor_msgs::msg::Range & m) {
        range_ = m.range;
        last_range_time_ = now();
        have_range_ = true;
      });
    stairs_sub_ = create_subscription<std_msgs::msg::Float64>(
      stairs_topic, 10, [this](const std_msgs::msg::Float64 & m) {
        last_vision_time_ = now();
        have_vision_ = true;
        if (sampling_) {stairs_samples_.push_back(m.data);}
      });
    if (!stairs_up_topic.empty()) {
      stairs_up_sub_ = create_subscription<std_msgs::msg::Float64>(
        stairs_up_topic, 10, [this](const std_msgs::msg::Float64 & m) {
          if (sampling_) {stairs_up_samples_.push_back(m.data);}
        });
    }
    if (!obstacle_up_topic.empty()) {
      obstacle_up_sub_ = create_subscription<std_msgs::msg::Float64>(
        obstacle_up_topic, 10, [this](const std_msgs::msg::Float64 & m) {
          if (sampling_) {obstacle_up_samples_.push_back(m.data);}
        });
    }
    obstacle_sub_ = create_subscription<std_msgs::msg::Float64>(
      obstacle_topic, 10, [this](const std_msgs::msg::Float64 & m) {
        if (sampling_) {obstacle_samples_.push_back(m.data);}
      });
    emote_client_ = rclcpp_action::create_client<ExecuteEmote>(this, emote_action);
    // ROS time: in simulation the behaviour follows the simulated clock.
    timer_ = rclcpp::create_timer(this, get_clock(), 100ms, [this]() {step();});
    set_state(State::WAIT_START, "waiting for /front_distance, the vision angles and the emote action server");
    // 'calleja auto stop' (SIGINT): stop the gait and cancel a climb in progress before the node goes. Without it the
    // emote action server would go on with the climb (the goal outlives its client).
    shutdown_cb_ = get_node_base_interface()->get_context()->add_pre_shutdown_callback([this]() {
          stop();
          emote_client_->async_cancel_all_goals();
          RCLCPP_WARN(get_logger(), "Shutting down: robot stopped and any emote in progress cancelled");
        });
  }

  ~StairClimberVision() override
  {
    get_node_base_interface()->get_context()->remove_pre_shutdown_callback(shutdown_cb_);
  }

private:
  static constexpr double kDt = 0.1;

  static const char * name(State s)
  {
    switch (s) {
      case State::WAIT_START: return "WAIT_START";
      case State::MEASURE: return "MEASURE";
      case State::BACKOFF: return "BACKOFF";
      case State::ON_TREAD: return "ON_TREAD";
      case State::TURN_AWAY: return "TURN_AWAY";
      case State::SIDESTEP: return "SIDESTEP";
      case State::FACE_STAIRS: return "FACE_STAIRS";
      case State::CORRECT: return "CORRECT";
      case State::APPROACH: return "APPROACH";
      case State::ALIGN_START: return "ALIGN_START";
      case State::ALIGN_SWEEP: return "ALIGN_SWEEP";
      case State::ALIGN_RETURN: return "ALIGN_RETURN";
      case State::CLIMB_WAIT: return "CLIMB_WAIT";
      case State::CLIMB: return "CLIMB";
      case State::DONE: return "DONE";
      case State::FAILED: return "FAILED";
    }
    return "?";
  }

  void set_state(State s, const std::string & why)
  {
    state_ = s;
    state_start_ = now();
    RCLCPP_INFO(get_logger(), "[%s] %s (estimate x %.3f y %.3f yaw %.1f deg)", name(s), why.c_str(), px_, py_, yaw_);
    std_msgs::msg::String msg;
    msg.data = std::string(name(s)) + ": " + why;
    state_pub_->publish(msg);
  }

  double elapsed() {return (now() - state_start_).seconds();}

  void send(double vx, double wz)
  {
    geometry_msgs::msg::Twist t;
    t.linear.x = vx;
    t.angular.z = wz;
    cmd_pub_->publish(t);
  }
  void stop() {send(0.0, 0.0);}
  // Crawl forward (dir = 1) or backward (dir = -1) for one tick and integrate the pose estimate.
  void crawl(int dir)
  {
    send(0.05 * dir, 0.0);
    const double d = (dir > 0 ? forward_speed_ : -backward_speed_) * kDt;
    px_ += d * std::cos(yaw_ * kDeg);
    py_ += d * std::sin(yaw_ * kDeg);
    travelled_ += std::abs(d);
  }
  // Spins towards target_deg (heading estimate, open loop); true when the estimate reaches it.
  bool spin_to(double target_deg)
  {
    const double err = target_deg - yaw_;
    if (std::abs(err) <= 0.5 * spin_rate_ * kDt) {
      stop();
      return true;
    }
    const double dir = err > 0.0 ? 1.0 : -1.0;
    send(0.0, 0.5 * dir);
    yaw_ += dir * spin_rate_ * kDt;
    return false;
  }

  bool sensor_ok() {return have_range_ && (now() - last_range_time_).seconds() < sensor_timeout_;}
  bool vision_ok() {return have_vision_ && (now() - last_vision_time_).seconds() < vision_timeout_;}
  bool closer_than(double d) {return range_ < d;}

  void fail(const std::string & why)
  {
    stop();
    set_state(State::FAILED, why);
  }

  // Start a measurement: stop, wait settle_wait_s and sample the angles for sample_s.
  void measure(Purpose p, const std::string & why)
  {
    purpose_ = p;
    sampling_ = false;
    stairs_samples_.clear();
    stairs_up_samples_.clear();
    obstacle_samples_.clear();
    obstacle_up_samples_.clear();
    range_samples_.clear();
    set_state(State::MEASURE, why);
  }

  // Median of the finite samples, NaN if fewer than min_valid of them are finite.
  double robust(const std::vector<double> & s) const
  {
    std::vector<double> ok;
    for (double v : s) {if (std::isfinite(v)) {ok.push_back(v);}}
    if (s.empty() || ok.size() < min_valid_ * s.size()) {return std::numeric_limits<double>::quiet_NaN();}
    return median(ok);
  }

  void step()
  {
    if (state_ == State::DONE || state_ == State::FAILED) {
      return;
    }
    if (state_ != State::WAIT_START && state_ != State::CLIMB && !sensor_ok()) {
      stop();  // HC-SR04 fault (no messages): wait without moving
      RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), 2000, "No /front_distance: robot stopped");
      return;
    }

    switch (state_) {
      case State::WAIT_START:
        if (!sensor_ok() || !emote_client_->action_server_is_ready()) {
          state_start_ = now();
        } else if (elapsed() > start_delay_ && (vision_ok() || elapsed() > start_delay_ + vision_wait_)) {
          // On the Pi the vision node needs ~10 s to start: wait for its angles (up to vision_wait_s), or the first
          // look (where the tube is) would use only the sonar.
          if (!vision_ok()) {
            RCLCPP_WARN(get_logger(), "No vision angles: going on with the sonar and dead reckoning only");
          }
          measure(Purpose::START, "look at the tube and the stairs");
        }
        break;

      case State::MEASURE: {
          const double t = elapsed();
          if (t < settle_wait_s_) {
            stop();
          } else if (t < settle_wait_s_ + sample_s_) {
            sampling_ = true;
            range_samples_.push_back(range_);
          } else {
            sampling_ = false;
            on_measured();
          }
          break;
        }

      case State::BACKOFF:
        if (travelled_ >= target_dist_) {
          stop();
          measure(Purpose::TUBE, "room to turn: look at the tube again");
        } else if (elapsed() > approach_timeout_) {
          fail("could not back off from the obstacle");
        } else {
          crawl(-1);
        }
        break;

      // After a climb the base is only ~4 cm from the edge of the tread. Turning there got the robot stuck in Gazebo
      // (hypothesis: a foot at the edge), so first crawl onto the tread.
      case State::ON_TREAD:
        if ((travelled_ >= tread_advance_ || closer_than(tread_stop_)) && straight_after_first_) {
          // The climb emote squares the robot against the riser, so after the first step only go straight:
          // turning on the tread is what made the robot fall in Gazebo (2026-12-16).
          stop();
          if (closer_than(riser_max_range_)) {
            start_approach("straight after the first step (riser " + fmt(range_) + " m)");
          } else {
            set_state(State::DONE, "no riser in front after " + std::to_string(steps_) + " steps: top reached");
          }
        } else if (travelled_ >= tread_advance_ || closer_than(tread_stop_)) {
          stop();
          corrections_ = 0;
          measure(Purpose::HEADING, "on the tread (riser " + fmt(range_) + " m): find the next riser");
        } else if (elapsed() > approach_timeout_) {
          fail("could not move onto the tread");
        } else {
          crawl(1);
        }
        break;

      case State::TURN_AWAY:
        if (spin_to(side_ * 90.0)) {
          if (closer_than(target_dist_ + 0.10)) {
            fail("something " + fmt(range_) + " m away on the " + side_name() + " side: cannot go around");
          } else {
            travelled_ = 0.0;
            set_state(State::SIDESTEP, "go " + fmt(target_dist_) + " m to the " + side_name());
          }
        }
        break;

      case State::SIDESTEP:
        if (closer_than(0.10)) {
          fail("something in the way while going to the side");
        } else if (travelled_ >= target_dist_) {
          stop();
          set_state(State::FACE_STAIRS, "beside the obstacle line: face the stairs");
        } else {
          crawl(1);
        }
        break;

      case State::FACE_STAIRS:
        if (spin_to(0.0)) {
          corrections_ = 0;
          measure(Purpose::HEADING, "check the heading with the stairs angle");
        }
        break;

      case State::CORRECT:
        if (spin_to(0.0)) {
          ++corrections_;
          measure(Purpose::HEADING, "check the heading again");
        }
        break;

      case State::APPROACH:
        if (closer_than(climb_trigger_)) {
          stop();
          set_state(State::CLIMB_WAIT, "riser at " + fmt(range_) + " m: stop the gait before the climb");
        } else if (elapsed() > approach_timeout_) {
          fail("riser not reached");
        } else if (steps_ == 0 && travelled_ >= recheck_distance_ && range_ > recheck_min_range_) {
          // Only on the floor: on a tread the sonar often reads ~0.2 m all the way and stopping to turn there made
          // the robot slide back to the edge in Gazebo. There the climb emote squares the robot against the riser.
          stop();
          corrections_ = 0;
          measure(Purpose::HEADING, "riser at " + fmt(range_) + " m: check the heading");
        } else {
          crawl(1);
        }
        break;

      // Fallback without the stairs angle (same as stairclimber_simple): the shortest echo while sweeping +-20 deg
      // in front of the riser is the perpendicular heading.
      case State::ALIGN_START:
        if (spin_to(-align_sweep_)) {
          sweep_.clear();
          set_state(State::ALIGN_SWEEP, "sweep in front of the riser");
        }
        break;

      case State::ALIGN_SWEEP:
        if (std::isfinite(range_) && range_ < riser_max_range_) {
          sweep_.emplace_back(yaw_, range_);
        }
        if (spin_to(align_sweep_)) {
          if (sweep_.empty()) {
            if (steps_ > 0) {
              set_state(State::DONE, "no riser in front after " + std::to_string(steps_) + " steps: top reached");
            } else {
              fail("no riser in front");
            }
            break;
          }
          double rmin = std::numeric_limits<double>::infinity();
          for (const auto & s : sweep_) {rmin = std::min(rmin, s.second);}
          double lo = 1e9, hi = -1e9;
          for (const auto & s : sweep_) {
            if (s.second <= rmin + align_tol_) {
              lo = std::min(lo, s.first);
              hi = std::max(hi, s.first);
            }
          }
          align_target_ = 0.5 * (lo + hi);
          set_state(State::ALIGN_RETURN, "riser at " + fmt(rmin) + " m, perpendicular at " + fmt(align_target_) +
            " deg");
        }
        break;

      case State::ALIGN_RETURN:
        if (spin_to(align_target_)) {
          yaw_ = 0.0;
          start_approach("facing the riser (sonar sweep)");
        }
        break;

      // An emote sent right after a gait stop sometimes ends at once without moving (Gazebo, 2026-12-16): wait first.
      case State::CLIMB_WAIT:
        if (elapsed() > settle_wait_s_) {send_climb();}
        break;

      case State::CLIMB:
      case State::DONE:
      case State::FAILED:
        break;
    }
  }

  void start_approach(const std::string & why)
  {
    travelled_ = 0.0;
    set_state(State::APPROACH, why + ": go forward to the riser");
  }

  // Use the angles sampled in MEASURE.
  void on_measured()
  {
    const double down = robust(stairs_samples_);
    const double up = robust(stairs_up_samples_);
    const double obstacle = robust(obstacle_samples_);
    const double range = robust(range_samples_);
    // Posture hypothesis (see the header comment). Expected angle from the heading estimate: -yaw.
    double stairs = down;
    const char * posture = "nose down";
    if (std::isfinite(up) &&
      (!std::isfinite(down) || std::abs(up / kDeg + yaw_) < std::abs(down / kDeg + yaw_)))
    {
      stairs = up;
      posture = "nose up";
    }
    RCLCPP_INFO(get_logger(), "measured: stairs %s deg (nose down %s, nose up %s: %s), obstacle %s / %s deg (nose down / up), sonar %s m",
      fmt(stairs / kDeg).c_str(), fmt(down / kDeg).c_str(), fmt(up / kDeg).c_str(),
      std::isfinite(stairs) ? posture : "not seen", fmt(obstacle / kDeg).c_str(),
      fmt(robust(obstacle_up_samples_) / kDeg).c_str(), fmt(range).c_str());
    // The stairs normal is the reference of the heading estimate: yaw = -angle.
    if (std::isfinite(stairs)) {
      yaw_ = -stairs / kDeg;
    }

    switch (purpose_) {
      case Purpose::START:
      case Purpose::TUBE: {
          // The bearing also depends on the posture: one candidate position per vision instance.
          std::vector<Pt> c;
          Pt p;
          if (tube_point(obstacle, range, p)) {c.push_back(p);}
          if (tube_point(robust(obstacle_up_samples_), range, p)) {c.push_back(p);}
          if (c.empty() && tube_point(std::isfinite(range) && range < obstacle_detect_ ? 0.0 : NAN, range, p)) {
            c.push_back(p);  // no bearing: a close sonar echo is a tube straight ahead (stairclimber_simple)
          }
          if (purpose_ == Purpose::START) {
            if (c.empty()) {
              corrections_ = 0;
              measure(Purpose::HEADING, "no obstacle in front: check the heading");
              return;
            }
            start_candidates_ = c;
            set_tube(conservative(c), "start, " + std::to_string(c.size()) + " candidate(s)");
          } else if (c.empty()) {
            RCLCPP_WARN(get_logger(), "tube lost after backing off: keep the first estimate");
          } else {
            // Two looks from two places: keep the candidates (one from each look) that agree best.
            double best = 1e9;
            Pt pick = c.front();
            for (const auto & a : start_candidates_) {
              for (const auto & b : c) {
                const double d = std::hypot(a.x - b.x, a.y - b.y);
                if (d < best) {best = d; pick = b;}
              }
            }
            if (best <= tube_match_dist_) {
              set_tube(pick, "after backing off, " + fmt(best) + " m from a first-look candidate");
            } else {
              // In Gazebo this was the base of the riser taken for the obstacle (the tube hides the middle of it).
              RCLCPP_WARN(get_logger(), "tube after backing off %.3f m away from the first look: keep the first look",
                best);
            }
          }
          plan_avoidance();
          return;
        }
      case Purpose::HEADING: {
          if (std::isfinite(obstacle) && tube_known_ && !passed_tube_check()) {
            return;  // plan_avoidance() started another sidestep
          }
          if (!std::isfinite(stairs)) {
            if (std::isfinite(range) && range < riser_max_range_) {
              set_state(State::ALIGN_START, "stairs not seen by the camera: align with the sonar");
            } else if (steps_ > 0) {
              set_state(State::DONE, "no stairs and no riser after " + std::to_string(steps_) + " steps: top reached");
            } else {
              start_approach("stairs not seen: keep the heading estimate");
            }
            return;
          }
          if (std::abs(yaw_) > heading_tol_ && corrections_ < (steps_ == 0 ? max_corrections_ : 1)) {
            set_state(State::CORRECT, "heading " + fmt(yaw_) + " deg off the stairs normal: turn");
            return;
          }
          start_approach("heading " + fmt(yaw_) + " deg from the stairs normal");
          return;
        }
    }
  }

  struct Pt {double x, y;};

  // Tube axis in the start frame seen at `bearing` (base_link) from the current pose. Distance: the sonar range when
  // the tube is in its cone, otherwise the current estimate or obstacle_default_distance.
  bool tube_point(double bearing, double range, Pt & p) const
  {
    if (!std::isfinite(bearing)) {return false;}
    const bool in_cone = std::abs(bearing / kDeg) < sonar_cone_deg_ + 3.0;
    const double dist = (in_cone && std::isfinite(range) && range < obstacle_detect_) ?
      sensor_x_ + range + obstacle_radius_ : (tube_known_ ? tube_distance() : obstacle_default_);
    const double a = yaw_ * kDeg + bearing;
    p = {px_ + dist * std::cos(a), py_ + dist * std::sin(a)};
    return true;
  }

  // Of several candidates, the one closest to the robot's line (it needs the longest sidestep).
  Pt conservative(const std::vector<Pt> & c) const
  {
    const double cy = std::cos(yaw_ * kDeg), sy = std::sin(yaw_ * kDeg);
    Pt best = c.front();
    for (const auto & p : c) {
      if (std::abs(-sy * (p.x - px_) + cy * (p.y - py_)) < std::abs(-sy * (best.x - px_) + cy * (best.y - py_))) {
        best = p;
      }
    }
    return best;
  }

  void set_tube(const Pt & p, const std::string & why)
  {
    tube_x_ = p.x;
    tube_y_ = p.y;
    tube_known_ = true;
    RCLCPP_INFO(get_logger(), "tube at (%.3f, %.3f) in the start frame (%s)", p.x, p.y, why.c_str());
  }

  // Tube centre in the start frame from its bearing (vision) and the sonar range when the tube is in the cone.
  // Without the bearing, a close sonar echo means a tube straight ahead (stairclimber_simple assumption).
  bool locate_tube(double bearing, double range)
  {
    double b;
    double dist;  // from base_link to the tube axis
    if (std::isfinite(bearing)) {
      b = bearing;
      const bool in_cone = std::abs(b / kDeg) < sonar_cone_deg_ + 3.0;
      dist = (in_cone && std::isfinite(range) && range < obstacle_detect_) ?
        sensor_x_ + range + obstacle_radius_ : (tube_known_ ? tube_distance() : obstacle_default_);
    } else if (std::isfinite(range) && range < obstacle_detect_) {
      b = 0.0;
      dist = sensor_x_ + range + obstacle_radius_;
    } else {
      return false;
    }
    const double a = yaw_ * kDeg + b;
    tube_x_ = px_ + dist * std::cos(a);
    tube_y_ = py_ + dist * std::sin(a);
    tube_known_ = true;
    RCLCPP_INFO(get_logger(), "tube at bearing %.1f deg, %.3f m: (%.3f, %.3f) in the start frame", b / kDeg, dist,
      tube_x_, tube_y_);
    return true;
  }

  double tube_distance() const {return std::hypot(tube_x_ - px_, tube_y_ - py_);}

  // From the current pose (facing the stairs): back off if the legs would hit the tube when turning, then sidestep.
  void plan_avoidance()
  {
    const double c = std::cos(yaw_ * kDeg), s = std::sin(yaw_ * kDeg);
    const double ahead = c * (tube_x_ - px_) + s * (tube_y_ - py_);
    const double lateral = -s * (tube_x_ - px_) + c * (tube_y_ - py_);  // + = tube to the left
    if (side_param_ == "left") {
      side_ = 1.0;
    } else if (side_param_ == "right") {
      side_ = -1.0;
    } else {
      side_ = lateral > 0.0 ? -1.0 : 1.0;  // auto: go round on the side away from the tube
      if (std::abs(lateral) < centred_) {side_ = -1.0;}  // centred: right, as stairclimber_simple
    }
    const double needed = lateral_needed_ + side_ * lateral;
    if (needed <= 0.02) {
      corrections_ = 0;
      measure(Purpose::HEADING, "tube " + fmt(lateral) + " m to the side: no need to go round it");
      return;
    }
    if (std::hypot(ahead, lateral) < spin_clearance_ && ahead > -0.05) {
      // Room for the legs when spinning: back off until the tube is spin_clearance from base_link.
      const double back = std::sqrt(std::max(0.0, spin_clearance_ * spin_clearance_ - lateral * lateral)) - ahead;
      if (back > 0.01) {
        travelled_ = 0.0;
        target_dist_ = back;
        set_state(State::BACKOFF, "tube " + fmt(ahead) + " m ahead, " + fmt(lateral) + " m to the side: back off " +
          fmt(back) + " m to turn");
        return;
      }
    }
    target_dist_ = needed;
    set_state(State::TURN_AWAY, "tube " + fmt(ahead) + " m ahead, " + fmt(lateral) + " m to the side: go " +
      fmt(needed) + " m to the " + side_name());
  }

  // Facing the stairs after the sidestep, the camera sees the tube only if it is still in the way (it should be
  // ~45 deg to the side, out of the 53 deg field of view). Returns false if it starts another sidestep.
  bool passed_tube_check()
  {
    const double bearing = robust(obstacle_samples_);
    // Only trust a bearing close to where the tube should be: with the riser seen square on and the stairs not
    // detected, the vision node can take the base of the riser for the obstacle (seen in Gazebo, 2026-12-16).
    const double expected = std::atan2(tube_y_ - py_, tube_x_ - px_) / kDeg - yaw_;
    if (std::abs(bearing / kDeg - expected) > tube_match_deg_) {
      RCLCPP_INFO(get_logger(), "obstacle at %.1f deg ignored: the tube should be at %.1f deg", bearing / kDeg,
        expected);
      return true;
    }
    if (!locate_tube(bearing, std::numeric_limits<double>::infinity())) {return true;}
    const double c = std::cos(yaw_ * kDeg), s = std::sin(yaw_ * kDeg);
    const double ahead = c * (tube_x_ - px_) + s * (tube_y_ - py_);
    const double lateral = -s * (tube_x_ - px_) + c * (tube_y_ - py_);
    if (ahead > 0.0 && side_ * lateral > -(lateral_needed_ - 0.02)) {
      if (++avoid_loops_ > 3) {
        fail("still in front of the obstacle after " + std::to_string(avoid_loops_) + " sidesteps");
        return false;
      }
      RCLCPP_WARN(get_logger(), "tube still in the way (%.3f m to the side): another sidestep", lateral);
      plan_avoidance();
      return false;
    }
    return true;
  }

  void send_climb()
  {
    set_state(State::CLIMB, "riser at " + fmt(range_) + " m: emote " + climb_emote_);
    ExecuteEmote::Goal goal;
    goal.emote_name = climb_emote_;
    rclcpp_action::Client<ExecuteEmote>::SendGoalOptions opts;
    opts.goal_response_callback = [this](const auto & handle) {
        if (!handle) {fail("emote " + climb_emote_ + " rejected");}
      };
    opts.result_callback = [this](const auto & result) {
        if (result.code != rclcpp_action::ResultCode::SUCCEEDED || !result.result->success) {
          fail("emote " + climb_emote_ + " failed: " + result.result->message);
          return;
        }
        const double took = elapsed();
        if (took < min_climb_s_) {
          // The emote ended without climbing: do not count the step, approach the riser again.
          if (++climb_retries_ > 2) {
            fail("emote " + climb_emote_ + " ended after " + fmt(took) + " s three times without climbing");
          } else {
            start_approach("emote " + climb_emote_ + " ended after " + fmt(took) + " s without climbing, retry");
          }
          return;
        }
        climb_retries_ = 0;
        ++steps_;
        yaw_ = 0.0;  // the emote squares the robot against the riser before climbing
        tube_known_ = false;  // the tube is below, behind the robot
        if (steps_ >= max_steps_) {
          set_state(State::DONE, std::to_string(steps_) + " steps climbed");
        } else {
          travelled_ = 0.0;
          set_state(State::ON_TREAD, "step " + std::to_string(steps_) + " climbed: crawl onto the tread");
        }
      };
    emote_client_->async_send_goal(goal, opts);
  }

  std::string side_name() const {return side_ > 0 ? "left" : "right";}
  static std::string fmt(double v)
  {
    char b[32];
    std::snprintf(b, sizeof(b), "%.3f", v);
    return b;
  }

  // Parameters
  std::string side_param_, climb_emote_;
  double obstacle_detect_, centred_, spin_clearance_, obstacle_radius_, obstacle_default_, half_width_, margin_, sensor_x_;
  double sonar_cone_deg_, tube_match_deg_, tube_match_dist_, settle_wait_s_, sample_s_, min_valid_, heading_tol_, recheck_distance_;
  double recheck_min_range_, tread_advance_, tread_stop_, align_sweep_, align_tol_, riser_max_range_, climb_trigger_, approach_timeout_;
  double forward_speed_, backward_speed_, spin_rate_, sensor_timeout_, vision_timeout_, start_delay_, vision_wait_;
  double lateral_needed_;
  int max_corrections_, max_steps_;
  bool straight_after_first_;
  double min_climb_s_;
  int climb_retries_{0};

  // State
  State state_{State::WAIT_START};
  Purpose purpose_{Purpose::START};
  rclcpp::Time state_start_;
  double range_{std::numeric_limits<double>::infinity()};
  rclcpp::Time last_range_time_, last_vision_time_;
  bool have_range_{false}, have_vision_{false};
  double px_{0.0}, py_{0.0}, yaw_{0.0};  // pose estimate (m, m, deg), start frame
  double tube_x_{0.0}, tube_y_{0.0};     // tube axis, start frame
  bool tube_known_{false};
  std::vector<Pt> start_candidates_;
  double side_{-1.0};
  double travelled_{0.0}, target_dist_{0.0}, align_target_{0.0};
  int corrections_{0}, avoid_loops_{0}, steps_{0};
  bool sampling_{false};
  std::vector<double> stairs_samples_, stairs_up_samples_, obstacle_samples_, obstacle_up_samples_, range_samples_;
  std::vector<std::pair<double, double>> sweep_;

  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr range_sub_;
  rclcpp::Subscription<std_msgs::msg::Float64>::SharedPtr stairs_sub_, stairs_up_sub_, obstacle_sub_, obstacle_up_sub_;
  rclcpp_action::Client<ExecuteEmote>::SharedPtr emote_client_;
  rclcpp::PreShutdownCallbackHandle shutdown_cb_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<StairClimberVision>());
  rclcpp::shutdown();
  return 0;
}
