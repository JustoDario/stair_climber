// stairclimber_simple: first high-level behaviour of Calleja for test 2 (avoid the obstacle and find the riser)
// followed by test 1 (climb). It assumes a FIXED scenario: the robot starts facing the stairs with an obstacle in
// front of it, between the robot and the first riser.
//
// Only sensor: /front_distance (sensor_msgs/Range, HC-SR04, real driver or stair_climber_sim_sensors). Motion:
// /cmd_vel (crawl of stair_climber_locomotion: forward, backward and spins) and the climb emote (ExecuteEmote).
// There is no odometry: the heading is estimated by integrating the commanded spins at the measured spin rate
// (spin_rate_dps) and the distances from the measured crawl speed; the sensor corrects both:
//  - while going past the obstacle, the robot turns towards it after every short stretch until it sees it again.
//    Range and heading of that echo give where the obstacle is (to the side and ahead), so the robot knows if it is
//    far enough to the side and when the obstacle is beside it. Only then does it look for the riser, so that it
//    does not take the obstacle for the riser.
//  - in front of the riser, a sweep finds the heading with the shortest distance to the wall: that is the heading
//    perpendicular to the riser.
//
// States:
//   WAIT_START -> APPROACH_OBSTACLE -> AVOID_BACKOFF (room to turn) -> AVOID_TURN_AWAY -> AVOID_SIDESTEP
//   -> AVOID_FACE_STAIRS -> [ALIGN_* (heading against the riser) -> AVOID_FORWARD -> AVOID_LOOK (find the obstacle
//   again) -> AVOID_LOOK_BACK] until the obstacle is beside the robot (too close to the side: AVOID_TURN_AWAY)
//   -> ALIGN_START -> ALIGN_SWEEP -> ALIGN_RETURN -> APPROACH_STEP -> CLIMB -> ALIGN_* (next step) ... -> DONE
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
#include "std_msgs/msg/string.hpp"

using namespace std::chrono_literals;
using ExecuteEmote = lsrc_interfaces::action::ExecuteEmote;

class StairClimberSimple : public rclcpp::Node
{
public:
  enum class State
  {
    WAIT_START, APPROACH_OBSTACLE, AVOID_BACKOFF, AVOID_TURN_AWAY, AVOID_SIDESTEP, AVOID_FACE_STAIRS,
    AVOID_FORWARD, AVOID_LOOK, AVOID_LOOK_BACK, ALIGN_START, ALIGN_SWEEP, ALIGN_RETURN, APPROACH_STEP, CLIMB,
    DONE, FAILED
  };

  StairClimberSimple()
  : Node("stairclimber_simple")
  {
    // See config/stairclimber_simple.yaml for the meaning and origin of each value.
    side_ = declare_parameter<std::string>("avoid_side", "right") == "left" ? 1.0 : -1.0;
    obstacle_detect_ = declare_parameter<double>("obstacle_detect_distance", 0.30);
    backoff_distance_ = declare_parameter<double>("backoff_distance", 0.22);
    obstacle_radius_ = declare_parameter<double>("obstacle_radius", 0.05);
    half_width_ = declare_parameter<double>("robot_half_width", 0.185);
    margin_ = declare_parameter<double>("lateral_margin", 0.07);
    pass_step_ = declare_parameter<double>("pass_step", 0.08);
    look_min_yaw_ = declare_parameter<double>("look_min_yaw_deg", 55.0);
    look_max_yaw_ = declare_parameter<double>("look_max_yaw_deg", 110.0);
    look_max_range_ = declare_parameter<double>("look_max_range", 0.8);
    max_avoid_loops_ = declare_parameter<int>("max_avoid_loops", 10);
    align_sweep_ = declare_parameter<double>("align_sweep_deg", 20.0);
    align_tol_ = declare_parameter<double>("align_tolerance", 0.005);
    riser_max_range_ = declare_parameter<double>("riser_max_range", 0.6);
    riser_stop_ = declare_parameter<double>("riser_stop_distance", 0.12);
    climb_trigger_ = declare_parameter<double>("climb_trigger_distance", 0.05);
    approach_timeout_ = declare_parameter<double>("approach_timeout_s", 120.0);
    climb_emote_ = declare_parameter<std::string>("climb_emote", "climb_178");
    max_steps_ = declare_parameter<int>("max_steps", 3);
    forward_speed_ = declare_parameter<double>("forward_speed", 0.0105);
    spin_rate_ = declare_parameter<double>("spin_rate_dps", 5.0);
    fov_half_deg_ = declare_parameter<double>("field_of_view_deg", 15.0) / 2.0;
    sensor_timeout_ = declare_parameter<double>("sensor_timeout_s", 0.5);
    lost_echo_s_ = declare_parameter<double>("lost_echo_s", 1.0);
    start_delay_ = declare_parameter<double>("start_delay_s", 3.0);
    const auto emote_action = declare_parameter<std::string>(
      "emote_action", "/stair_climber/execute_emote");
    lateral_needed_ = half_width_ + margin_ + obstacle_radius_;

    cmd_pub_ = create_publisher<geometry_msgs::msg::Twist>("cmd_vel", 10);
    state_pub_ = create_publisher<std_msgs::msg::String>("~/state", rclcpp::QoS(1).transient_local());
    range_sub_ = create_subscription<sensor_msgs::msg::Range>(
      "front_distance", 10, [this](const sensor_msgs::msg::Range & m) {
        range_ = m.range;
        last_range_time_ = now();
        have_range_ = true;
      });
    emote_client_ = rclcpp_action::create_client<ExecuteEmote>(this, emote_action);
    // ROS time: in simulation the behaviour follows the simulated clock.
    timer_ = rclcpp::create_timer(this, get_clock(), 100ms, [this]() {step();});
    set_state(State::WAIT_START, "waiting for /front_distance and the emote action server");
  }

private:
  static constexpr double kDt = 0.1;

  static const char * name(State s)
  {
    switch (s) {
      case State::WAIT_START: return "WAIT_START";
      case State::APPROACH_OBSTACLE: return "APPROACH_OBSTACLE";
      case State::AVOID_BACKOFF: return "AVOID_BACKOFF";
      case State::AVOID_TURN_AWAY: return "AVOID_TURN_AWAY";
      case State::AVOID_SIDESTEP: return "AVOID_SIDESTEP";
      case State::AVOID_FACE_STAIRS: return "AVOID_FACE_STAIRS";
      case State::AVOID_FORWARD: return "AVOID_FORWARD";
      case State::AVOID_LOOK: return "AVOID_LOOK";
      case State::AVOID_LOOK_BACK: return "AVOID_LOOK_BACK";
      case State::ALIGN_START: return "ALIGN_START";
      case State::ALIGN_SWEEP: return "ALIGN_SWEEP";
      case State::ALIGN_RETURN: return "ALIGN_RETURN";
      case State::APPROACH_STEP: return "APPROACH_STEP";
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
    RCLCPP_INFO(get_logger(), "[%s] %s (heading estimate %.1f deg)", name(s), why.c_str(), yaw_);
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
  void forward() {send(0.05, 0.0);}
  void backward() {send(-0.05, 0.0);}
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
  // Something in front closer than d (-inf, closer than 2 cm, also counts).
  bool closer_than(double d) {return range_ < d;}

  void fail(const std::string & why)
  {
    stop();
    set_state(State::FAILED, why);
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
        } else if (elapsed() > start_delay_) {
          set_state(State::APPROACH_OBSTACLE, "go forward until the obstacle");
        }
        break;

      case State::APPROACH_OBSTACLE:
        if (closer_than(obstacle_detect_)) {
          sidestep_ = lateral_needed_;
          last_finite_ = now();
          set_state(State::AVOID_BACKOFF, "obstacle at " + fmt(range_) + " m: back off to " +
            fmt(backoff_distance_) + " m to have room to turn");
        } else if (elapsed() > approach_timeout_) {
          fail("no obstacle found");
        } else {
          forward();
        }
        break;

      case State::AVOID_BACKOFF:
        // The legs reach robot_half_width to the sides: turning in place needs that much room around the robot.
        // A lost echo (+inf, e.g. while the head pitches) does not count as "far" until it lasts lost_echo_s.
        if (std::isfinite(range_)) {
          last_finite_ = now();
        }
        if ((std::isfinite(range_) && range_ >= backoff_distance_) ||
          (now() - last_finite_).seconds() > lost_echo_s_)
        {
          stop();
          // Where the obstacle is, relative to the sensor: straight ahead.
          obs_ahead_ = (std::isfinite(range_) ? range_ : backoff_distance_) + obstacle_radius_;
          obs_side_ = 0.0;
          set_state(State::AVOID_TURN_AWAY, "obstacle " + fmt(obs_ahead_) + " m ahead: turn " + side_name());
        } else if (elapsed() > approach_timeout_) {
          fail("could not back off from the obstacle");
        } else {
          backward();
        }
        break;

      case State::AVOID_TURN_AWAY:
        if (spin_to(side_ * 90.0)) {
          if (closer_than(sidestep_ + 0.10)) {
            fail("something " + fmt(range_) + " m away on the " + side_name() + " side: cannot go around");
          } else {
            set_state(State::AVOID_SIDESTEP, "go " + fmt(sidestep_) + " m to the " + side_name());
          }
        }
        break;

      case State::AVOID_SIDESTEP:
        if (closer_than(0.10)) {
          fail("something in the way while going to the side");
        } else if (elapsed() >= sidestep_ / forward_speed_) {
          stop();
          obs_side_ += sidestep_;
          set_state(State::AVOID_FACE_STAIRS, "face the stairs again");
        } else {
          forward();
        }
        break;

      case State::AVOID_FACE_STAIRS:
        if (spin_to(0.0)) {
          // Correct the heading against the riser before going on (the obstacle is out of the sweep, > 50 deg).
          passing_ = true;
          set_state(State::ALIGN_START, "facing the stairs: correct the heading against the riser");
        }
        break;

      case State::AVOID_FORWARD:
        if (closer_than(riser_stop_)) {
          stop();
          passing_ = false;
          set_state(State::ALIGN_START, "riser " + fmt(range_) + " m ahead before passing the obstacle: align");
        } else if (elapsed() >= stretch_ / forward_speed_) {
          stop();
          obs_ahead_ -= stretch_;
          set_state(State::AVOID_LOOK, "turn towards the obstacle to find it again (expected " +
            fmt(obs_side_) + " m to the side, " + fmt(obs_ahead_) + " m ahead)");
        } else {
          forward();
        }
        break;

      case State::AVOID_LOOK: {
          // Heading towards the obstacle side (0 = facing the stairs). Below look_min_yaw the sensor can see the
          // riser, so only echoes beyond it are taken as the obstacle.
          const double towards = -side_ * yaw_;
          if (towards >= look_min_yaw_ && closer_than(look_max_range_)) {
            // The echo comes from the edge of the cone that turns first onto the obstacle; its centre is a bit
            // further round.
            const double dist = range_ + obstacle_radius_;
            const double bearing = (towards + fov_half_deg_) * M_PI / 180.0 +
              std::atan2(obstacle_radius_, dist);
            obs_side_ = dist * std::sin(bearing);
            obs_ahead_ = dist * std::cos(bearing);
            ++avoid_loops_;
            set_state(State::AVOID_LOOK_BACK, "obstacle at " + fmt(range_) + " m, " + fmt(towards) + " deg: " +
              fmt(obs_side_) + " m to the side, " + fmt(obs_ahead_) + " m ahead. Face the stairs");
          } else if (spin_to(-side_ * look_max_yaw_)) {
            // Not seen: it is behind the robot or far to the side, so it is out of the way.
            obs_ahead_ = -1.0;
            obs_side_ = lateral_needed_;
            set_state(State::AVOID_LOOK_BACK, "obstacle not seen again: out of the way. Face the stairs");
          }
          break;
        }

      case State::AVOID_LOOK_BACK:
        if (spin_to(0.0)) {
          if (obs_side_ < lateral_needed_ - 0.02) {
            if (avoid_loops_ >= max_avoid_loops_) {
              fail("still too close to the obstacle after " + std::to_string(avoid_loops_) + " tries");
              break;
            }
            sidestep_ = lateral_needed_ - obs_side_ + 0.03;
            set_state(State::AVOID_TURN_AWAY, "only " + fmt(obs_side_) + " m to the side (need " +
              fmt(lateral_needed_) + "): go " + fmt(sidestep_) + " m more");
          } else if (obs_ahead_ > 0.0) {
            passing_ = true;
            set_state(State::ALIGN_START, "correct the heading against the riser");
          } else {
            passing_ = false;
            set_state(State::ALIGN_START, "obstacle beside the robot: what is ahead now is the riser. Align");
          }
        }
        break;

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
            if (passing_) {
              align_target_ = 0.0;  // riser not seen from here: keep the heading estimate
              set_state(State::ALIGN_RETURN, "riser not seen: keep the heading estimate");
              break;
            }
            if (steps_ > 0) {
              set_state(State::DONE, "no riser in front after " + std::to_string(steps_) + " steps: top reached");
            } else {
              fail("no riser in front");
            }
            break;
          }
          // Shortest distance = perpendicular to the wall. With the 15 deg cone the minimum is a plateau: take
          // the middle of the headings within align_tolerance of the minimum.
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
          set_state(State::ALIGN_RETURN, "riser at " + fmt(rmin) + " m, perpendicular at " +
            fmt(align_target_) + " deg");
        }
        break;

      case State::ALIGN_RETURN:
        if (spin_to(align_target_)) {
          yaw_ = 0.0;  // new reference: facing the riser
          if (passing_) {
            start_pass_stretch();
          } else {
            set_state(State::APPROACH_STEP, "facing the riser (" + fmt(range_) + " m): go forward");
          }
        }
        break;

      case State::APPROACH_STEP:
        if (closer_than(climb_trigger_)) {
          stop();
          send_climb();
        } else if (elapsed() > approach_timeout_) {
          fail("riser not reached");
        } else {
          forward();
        }
        break;

      case State::CLIMB:
      case State::DONE:
      case State::FAILED:
        break;
    }
  }

  // Next stretch past the obstacle: until it is beside the sensor, at most pass_step.
  void start_pass_stretch()
  {
    stretch_ = std::clamp(obs_ahead_ + 0.01, 0.02, pass_step_);
    set_state(State::AVOID_FORWARD, "go " + fmt(stretch_) + " m forward past the obstacle");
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
        ++steps_;
        yaw_ = 0.0;  // the emote squares the robot against the riser before climbing
        if (steps_ >= max_steps_) {
          set_state(State::DONE, std::to_string(steps_) + " steps climbed");
        } else {
          set_state(State::ALIGN_START, "step " + std::to_string(steps_) + " climbed: find the next riser");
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
  double side_, obstacle_detect_, backoff_distance_, obstacle_radius_, half_width_, margin_, pass_step_;
  double look_min_yaw_, look_max_yaw_, look_max_range_, align_sweep_, align_tol_, riser_max_range_, riser_stop_;
  double climb_trigger_, approach_timeout_, forward_speed_, spin_rate_, fov_half_deg_, sensor_timeout_;
  double start_delay_, lateral_needed_, lost_echo_s_;
  int max_avoid_loops_, max_steps_;
  std::string climb_emote_;

  // State
  State state_{State::WAIT_START};
  rclcpp::Time state_start_;
  double range_{std::numeric_limits<double>::infinity()};
  rclcpp::Time last_range_time_;
  rclcpp::Time last_finite_;
  bool have_range_{false};
  double yaw_{0.0};        // heading estimate (deg), 0 = facing the stairs, + = left
  double obs_side_{0.0};   // obstacle centre: to the side of the robot (towards the starting line) ...
  double obs_ahead_{0.0};  // ... and ahead of the sensor, along the stairs direction (m)
  double sidestep_{0.0}, stretch_{0.0}, align_target_{0.0};
  int avoid_loops_{0}, steps_{0};
  bool passing_{false};    // aligning while going past the obstacle (then go on passing, not to the riser)
  std::vector<std::pair<double, double>> sweep_;  // (heading, range) while sweeping in front of the riser

  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr range_sub_;
  rclcpp_action::Client<ExecuteEmote>::SharedPtr emote_client_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<StairClimberSimple>());
  rclcpp::shutdown();
  return 0;
}
