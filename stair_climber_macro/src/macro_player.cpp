// macro_player: plays a macro recorded with macro_teleop (calleja play <name>), one segment after the other.
//
// - Crawl segments (avanzar, retroceder, girar_*, pausa): the recorded cmd_vel for the recorded time, at 20 Hz.
// - Emote segments: the action goal, waiting for its result. The macro stops if the emote is rejected, fails,
//   ends much sooner than recorded (min_emote_fraction) or takes too long (timeout: cancelled).
// - Health: /front_distance and /joint_states must keep arriving. If one goes silent the robot stops and the clock of
//   the segment waits; after sensor_wait_s without it the macro fails. The action server must be there to start.
// - Commands (std_msgs/String on command_topic, or a line in command_file): pausa, continuar, parar.
//   pausa only pauses crawl segments (an emote cannot be paused: parar stops it where it is).
//   With step_mode every segment waits for "continuar".
// - State on state_topic (/calleja/behavior_state, read by the LEDs): "MACRO: ...", "PAUSED: ...", "DONE(n): ...",
//   "FAILED: ...", "STOPPED: ...".
// - SIGINT (calleja play stop / calleja stop): cmd_vel 0 and the emote in progress is cancelled before exiting.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>

#include "geometry_msgs/msg/twist.hpp"
#include "lsrc_interfaces/action/execute_emote.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "std_msgs/msg/string.hpp"
#include "stair_climber_macro/macro_file.hpp"

using namespace std::chrono_literals;
using ExecuteEmote = lsrc_interfaces::action::ExecuteEmote;
using GoalHandle = rclcpp_action::ClientGoalHandle<ExecuteEmote>;

class MacroPlayer : public rclcpp::Node
{
public:
  MacroPlayer()
  : Node("macro_player")
  {
    const auto file = declare_parameter<std::string>("file", "");
    start_ = static_cast<size_t>(std::max<int64_t>(1, declare_parameter<int64_t>("start_segment", 1)));
    step_mode_ = declare_parameter<bool>("step_mode", false);
    sensor_timeout_ = declare_parameter<double>("sensor_timeout_s", 0.5);
    joints_timeout_ = declare_parameter<double>("joints_timeout_s", 1.0);
    sensor_wait_ = declare_parameter<double>("sensor_wait_s", 5.0);
    start_wait_ = declare_parameter<double>("start_wait_s", 60.0);
    min_emote_fraction_ = declare_parameter<double>("min_emote_fraction", 0.8);
    emote_margin_ = declare_parameter<double>("emote_timeout_margin_s", 20.0);
    command_file_ = declare_parameter<std::string>("command_file", "");

    macro_ = stair_climber_macro::load_macro(file);   // throws with the reason
    for (size_t i = 0; i < macro_.segments.size(); ++i) {
      const auto & s = macro_.segments[i];
      if (s.type == "emote" && s.result != "ok") {
        throw std::runtime_error("tramo " + std::to_string(i + 1) + ": el emote " + s.emote + " acabó '" + s.result +
                "' al grabar. Edita el fichero (resultado: ok si debe repetirse, o borra el tramo)");
      }
    }
    if (start_ > macro_.segments.size()) {
      throw std::runtime_error("start_segment " + std::to_string(start_) + " > " +
              std::to_string(macro_.segments.size()) + " tramos");
    }

    cmd_pub_ = create_publisher<geometry_msgs::msg::Twist>(declare_parameter<std::string>("cmd_vel", "/cmd_vel"), 10);
    state_pub_ = create_publisher<std_msgs::msg::String>(
      declare_parameter<std::string>("state_topic", "/calleja/behavior_state"), rclcpp::QoS(10).transient_local());
    range_sub_ = create_subscription<sensor_msgs::msg::Range>(
      declare_parameter<std::string>("range_topic", "/front_distance"), 10,
      [this](const sensor_msgs::msg::Range &) {last_range_ = now();});
    joints_sub_ = create_subscription<sensor_msgs::msg::JointState>(
      declare_parameter<std::string>("joint_states_topic", "/joint_states"), rclcpp::SensorDataQoS(),
      [this](const sensor_msgs::msg::JointState &) {last_joints_ = now();});
    command_sub_ = create_subscription<std_msgs::msg::String>(
      declare_parameter<std::string>("command_topic", "/calleja/macro/command"), 10,
      [this](const std_msgs::msg::String & m) {command(m.data);});
    emote_client_ = rclcpp_action::create_client<ExecuteEmote>(
      this, declare_parameter<std::string>("emote_action", "/stair_climber/execute_emote"));

    shutdown_cb_ = get_node_base_interface()->get_context()->add_pre_shutdown_callback([this]() {
          stop();
          if (goal_) {emote_client_->async_cancel_goal(goal_);}
        });
    timer_ = rclcpp::create_timer(this, get_clock(), 50ms, [this]() {tick();});
    double total = 0.0;
    for (const auto & s : macro_.segments) {total += s.duration_s;}
    state("WAIT_START", "macro " + macro_.name + " (" + std::to_string(macro_.segments.size()) + " tramos, " +
      fmt(total) + " s), empieza en el tramo " + std::to_string(start_) + ": esperando al robot");
  }

  ~MacroPlayer() override
  {
    get_node_base_interface()->get_context()->remove_pre_shutdown_callback(shutdown_cb_);
  }

private:
  enum class Phase {WAIT_START, RUN, DONE};

  static std::string fmt(double v)
  {
    char b[32];
    std::snprintf(b, sizeof(b), "%.1f", v);
    return b;
  }

  void state(const std::string & name, const std::string & why)
  {
    std_msgs::msg::String m;
    m.data = name + ": " + why;
    state_pub_->publish(m);
    if (name == "FAILED") {
      RCLCPP_ERROR(get_logger(), "%s", m.data.c_str());
    } else {
      RCLCPP_INFO(get_logger(), "%s", m.data.c_str());
    }
  }

  void send(double vx, double wz)
  {
    geometry_msgs::msg::Twist t;
    t.linear.x = vx;
    t.angular.z = wz;
    cmd_pub_->publish(t);
  }
  void stop() {send(0.0, 0.0);}

  bool fresh(const rclcpp::Time & t, double timeout) {return t.nanoseconds() > 0 && (now() - t).seconds() < timeout;}

  void finish(const std::string & name, const std::string & why)
  {
    stop();
    if (goal_ && name != "DONE") {emote_client_->async_cancel_goal(goal_);}
    goal_.reset();
    phase_ = Phase::DONE;
    state(name, why);
    // Exit a moment later (the state message has to go out); calleja-play then ends by itself.
    exit_timer_ = create_wall_timer(2s, []() {rclcpp::shutdown();});
  }

  void command(const std::string & raw)
  {
    std::string c = raw;
    while (!c.empty() && (c.back() == '\n' || c.back() == ' ')) {c.pop_back();}
    if (phase_ == Phase::DONE || c.empty()) {return;}
    if (c == "parar") {
      finish("STOPPED", "parada a mano en el tramo " + std::to_string(index_ + 1));
    } else if (c == "pausa") {
      if (phase_ == Phase::RUN && current().type == "emote" && emote_sent_) {
        RCLCPP_WARN(get_logger(), "Un emote no se puede pausar: 'parar' lo detiene donde está");
        return;
      }
      paused_ = true;
      stop();
      state("PAUSED", "tramo " + std::to_string(index_ + 1) + " en pausa (continuar / parar)");
    } else if (c == "continuar") {
      if (paused_) {
        paused_ = false;
        state("MACRO", "continúa el tramo " + std::to_string(index_ + 1));
      }
    } else {
      RCLCPP_WARN(get_logger(), "Orden desconocida '%s' (pausa, continuar, parar)", c.c_str());
    }
  }

  void read_command_file()
  {
    if (command_file_.empty()) {return;}
    std::ifstream f(command_file_);
    if (!f) {return;}
    std::string line;
    std::getline(f, line);
    f.close();
    std::remove(command_file_.c_str());
    command(line);
  }

  const stair_climber_macro::Segment & current() const {return macro_.segments[index_];}

  void begin_segment()
  {
    const auto & s = current();
    remaining_ = s.duration_s;
    emote_sent_ = false;
    goal_.reset();
    std::string what = s.type == "emote" ? "emote " + s.emote : s.type;
    if (step_mode_) {
      paused_ = true;
      stop();
      state("PAUSED", "tramo " + std::to_string(index_ + 1) + "/" + std::to_string(macro_.segments.size()) + " " +
        what + " (" + fmt(s.duration_s) + " s) listo: 'continuar' para hacerlo");
    } else {
      state("MACRO", "tramo " + std::to_string(index_ + 1) + "/" + std::to_string(macro_.segments.size()) + " " +
        what + " (" + fmt(s.duration_s) + " s)");
    }
  }

  void next_segment()
  {
    if (current().type == "emote") {++climbs_;}
    ++index_;
    if (index_ >= macro_.segments.size()) {
      finish("DONE(" + std::to_string(climbs_) + ")", "macro " + macro_.name + " terminada, " +
        std::to_string(climbs_) + " emote(s)");
      return;
    }
    begin_segment();
  }

  void send_emote()
  {
    const auto & s = current();
    emote_sent_ = true;
    emote_done_ = false;
    emote_start_ = now();
    ExecuteEmote::Goal goal;
    goal.emote_name = s.emote;
    rclcpp_action::Client<ExecuteEmote>::SendGoalOptions opts;
    opts.goal_response_callback = [this](const GoalHandle::SharedPtr & g) {
        if (!g) {emote_done_ = true; emote_code_ = rclcpp_action::ResultCode::ABORTED; emote_msg_ = "rechazado";}
        goal_ = g;
      };
    opts.result_callback = [this](const GoalHandle::WrappedResult & r) {
        emote_done_ = true;
        emote_code_ = r.code;
        emote_msg_ = r.result ? r.result->message : "";
      };
    emote_client_->async_send_goal(goal, opts);
  }

  void tick()
  {
    read_command_file();
    if (phase_ == Phase::DONE) {return;}
    // Real time since the last tick: on a loaded Pi the timer is late, and the segments must last what was recorded.
    const rclcpp::Time t = now();
    const double dt = last_tick_.nanoseconds() > 0 ? std::clamp((t - last_tick_).seconds(), 0.0, 0.2) : 0.05;
    last_tick_ = t;

    if (phase_ == Phase::WAIT_START) {
      // Started here, not in the constructor: with use_sim_time the clock is 0 until the first /clock.
      if (wait_start_.nanoseconds() == 0) {wait_start_ = t;}
      const bool ok = fresh(last_range_, sensor_timeout_) && fresh(last_joints_, joints_timeout_) &&
        emote_client_->action_server_is_ready();
      if (ok) {
        phase_ = Phase::RUN;
        index_ = start_ - 1;
        begin_segment();
      } else if ((now() - wait_start_).seconds() > start_wait_) {
        finish("FAILED", "el robot no está listo tras " + fmt(start_wait_) +
          " s (/front_distance, /joint_states o el servidor de emotes)");
      }
      return;
    }

    const auto & s = current();
    if (s.type == "emote") {
      if (!emote_sent_) {
        if (paused_) {return;}
        if (!emote_client_->action_server_is_ready()) {
          finish("FAILED", "tramo " + std::to_string(index_ + 1) + ": no hay servidor de emotes");
          return;
        }
        stop();
        send_emote();
        return;
      }
      const double elapsed = (now() - emote_start_).seconds();
      if (emote_done_) {
        if (emote_code_ != rclcpp_action::ResultCode::SUCCEEDED) {
          finish("FAILED", "tramo " + std::to_string(index_ + 1) + ": emote " + s.emote + " " + emote_msg_);
        } else if (elapsed < min_emote_fraction_ * s.duration_s) {
          finish("FAILED", "tramo " + std::to_string(index_ + 1) + ": emote " + s.emote + " acabó en " + fmt(elapsed) +
            " s (grabado " + fmt(s.duration_s) + " s): no se ha hecho entero");
        } else {
          goal_.reset();
          next_segment();
        }
      } else if (elapsed > 1.5 * s.duration_s + emote_margin_) {
        finish("FAILED", "tramo " + std::to_string(index_ + 1) + ": emote " + s.emote + " sin terminar tras " +
          fmt(elapsed) + " s: cancelado");
      }
      return;
    }

    // Crawl segment
    if (paused_) {
      stop();
      return;
    }
    const bool healthy = fresh(last_range_, sensor_timeout_) && fresh(last_joints_, joints_timeout_);
    if (!healthy) {
      stop();
      if (unhealthy_since_.nanoseconds() == 0) {
        unhealthy_since_ = now();
        RCLCPP_WARN(get_logger(), "Sin /front_distance o /joint_states: robot parado, tramo %zu en espera", index_ + 1);
      } else if ((now() - unhealthy_since_).seconds() > sensor_wait_) {
        finish("FAILED", "tramo " + std::to_string(index_ + 1) + ": sin /front_distance o /joint_states durante " +
          fmt(sensor_wait_) + " s");
      }
      return;
    }
    unhealthy_since_ = rclcpp::Time(0, 0, get_clock()->get_clock_type());
    send(s.vx, s.wz);
    remaining_ -= dt;
    if (remaining_ <= 0.0) {next_segment();}
  }

  stair_climber_macro::Macro macro_;
  size_t start_{1}, index_{0};
  int climbs_{0};
  bool step_mode_{false}, paused_{false};
  double sensor_timeout_, joints_timeout_, sensor_wait_, start_wait_, min_emote_fraction_, emote_margin_;
  std::string command_file_;
  Phase phase_{Phase::WAIT_START};
  double remaining_{0.0};

  rclcpp::Time last_range_{0, 0, RCL_ROS_TIME}, last_joints_{0, 0, RCL_ROS_TIME};
  rclcpp::Time wait_start_{0, 0, RCL_ROS_TIME}, unhealthy_since_{0, 0, RCL_ROS_TIME};
  rclcpp::Time emote_start_{0, 0, RCL_ROS_TIME}, last_tick_{0, 0, RCL_ROS_TIME};

  bool emote_sent_{false}, emote_done_{false};
  rclcpp_action::ResultCode emote_code_{rclcpp_action::ResultCode::UNKNOWN};
  std::string emote_msg_;
  GoalHandle::SharedPtr goal_;

  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr range_sub_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr joints_sub_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr command_sub_;
  rclcpp_action::Client<ExecuteEmote>::SharedPtr emote_client_;
  rclcpp::TimerBase::SharedPtr timer_, exit_timer_;
  rclcpp::PreShutdownCallbackHandle shutdown_cb_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  std::shared_ptr<MacroPlayer> node;
  try {
    node = std::make_shared<MacroPlayer>();
  } catch (const std::exception & e) {
    std::fprintf(stderr, "macro_player: %s\n", e.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
