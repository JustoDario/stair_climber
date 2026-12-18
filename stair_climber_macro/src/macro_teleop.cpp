// macro_teleop: keyboard teleoperation of Calleja that records what the expert does, as a macro of segments
// (stair_climber_macro/macro_file.hpp) that macro_player plays back. Run it in a terminal (calleja grabar <name>):
//
//   i avanzar   , retroceder   j girar izq.   l girar der.   k / espacio parar
//   q / z  +10 % / -10 % de velocidad     e  subida (climb_emote; se confirma con s)
//   x  cancelar el emote en curso         f  terminar y guardar (Ctrl+C también guarda)
//
// Each key starts a segment and closes the previous one with its duration. The file is written again after every
// segment, so a dropped SSH loses at most the segment in progress. The time before the first key and the pause
// after the last movement are not recorded.

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <ctime>
#include <filesystem>
#include <memory>
#include <string>

#include "geometry_msgs/msg/twist.hpp"
#include "lsrc_interfaces/action/execute_emote.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "stair_climber_macro/macro_file.hpp"

using namespace std::chrono_literals;
using ExecuteEmote = lsrc_interfaces::action::ExecuteEmote;
using stair_climber_macro::Segment;

namespace
{
std::atomic<bool> g_hangup{false};
void on_hangup(int) {g_hangup = true;}
}  // namespace

class MacroTeleop : public rclcpp::Node
{
public:
  MacroTeleop()
  : Node("macro_teleop")
  {
    file_ = declare_parameter<std::string>("file", "");
    macro_.name = declare_parameter<std::string>("name", "");
    linear_ = declare_parameter<double>("linear", 0.5);     // reference speed of the gait (factor 1)
    angular_ = declare_parameter<double>("angular", 1.0);
    climb_emote_ = declare_parameter<std::string>("climb_emote", "climb_178_real");
    if (file_.empty()) {throw std::runtime_error("falta el parámetro file (ruta del YAML de la macro)");}
    if (std::filesystem::exists(file_)) {
      throw std::runtime_error(file_ + " ya existe: las grabaciones no se sobrescriben, usa otro nombre");
    }
    if (macro_.name.empty()) {macro_.name = std::filesystem::path(file_).stem().string();}
    char buf[32];
    const std::time_t t = std::time(nullptr);
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    macro_.recorded = buf;

    cmd_pub_ = create_publisher<geometry_msgs::msg::Twist>(declare_parameter<std::string>("cmd_vel", "/cmd_vel"), 10);
    range_sub_ = create_subscription<sensor_msgs::msg::Range>(
      declare_parameter<std::string>("range_topic", "/front_distance"), 10,
      [this](const sensor_msgs::msg::Range & m) {range_ = m.range; range_time_ = steady_.now();});
    emote_client_ = rclcpp_action::create_client<ExecuteEmote>(
      this, declare_parameter<std::string>("emote_action", "/stair_climber/execute_emote"));

    raw_terminal(true);
    timer_ = create_wall_timer(50ms, [this]() {tick();});
    say("GRABANDO '" + macro_.name + "' en " + file_);
    say("i avanzar | , retroceder | j/l girar | k o espacio parar | q/z velocidad | e subida (" + climb_emote_ +
      ") | x cancelar emote | f terminar y guardar");
    say("Velocidad: " + fmt(linear_) + " m/s, " + fmt(angular_) + " rad/s. La grabación empieza con la primera tecla.");
  }

  ~MacroTeleop() override {raw_terminal(false);}

  // Closes the recording: cancels an emote in progress, drops the final pause, saves. Called once at the end.
  void finish()
  {
    if (finished_) {return;}
    finished_ = true;
    stop_robot();
    if (emote_active_) {
      if (goal_) {emote_client_->async_cancel_goal(goal_);}
      Segment s;
      s.type = "emote";
      s.emote = emote_name_;
      s.duration_s = (steady_.now() - emote_start_).seconds();
      s.result = "cancelado";
      macro_.segments.push_back(s);
      emote_active_ = false;
    } else if (started_ && cur_type_ != "pausa") {
      close_segment();
    }
    if (!macro_.segments.empty()) {save();}
    double total = 0.0;
    for (const auto & s : macro_.segments) {total += s.duration_s;}
    say(macro_.segments.empty() ? "Nada grabado: no se crea el fichero." :
      "Guardado: " + std::to_string(macro_.segments.size()) + " tramos, " + fmt(total) + " s, en " + file_);
    raw_terminal(false);
  }

private:
  static std::string fmt(double v)
  {
    char b[32];
    std::snprintf(b, sizeof(b), "%.2f", v);
    return b;
  }

  void say(const std::string & text)
  {
    // Raw terminal: return to column 0 explicitly. Ignore errors (the SSH may be gone).
    const std::string line = "\r" + text + "\n";
    (void)!::write(STDOUT_FILENO, line.data(), line.size());
  }

  void raw_terminal(bool on)
  {
    if (!isatty(STDIN_FILENO)) {return;}
    if (on && !raw_) {
      tcgetattr(STDIN_FILENO, &saved_);
      termios t = saved_;
      t.c_lflag &= ~(ICANON | ECHO);   // keys without Enter, not echoed; Ctrl+C still sends SIGINT
      t.c_cc[VMIN] = 0;
      t.c_cc[VTIME] = 0;
      tcsetattr(STDIN_FILENO, TCSANOW, &t);
      raw_ = true;
    } else if (!on && raw_) {
      tcsetattr(STDIN_FILENO, TCSANOW, &saved_);
      raw_ = false;
    }
  }

  double sonar() const
  {
    return (steady_.now() - range_time_).seconds() < 0.5 ? range_ : std::nan("");
  }

  void publish(double vx, double wz)
  {
    geometry_msgs::msg::Twist t;
    t.linear.x = vx;
    t.angular.z = wz;
    cmd_pub_->publish(t);
  }

  void stop_robot() {for (int i = 0; i < 3; ++i) {publish(0.0, 0.0);}}

  void save()
  {
    try {
      stair_climber_macro::save_macro(macro_, file_);
    } catch (const std::exception & e) {
      say(std::string("ERROR al guardar: ") + e.what());
    }
  }

  void close_segment()
  {
    Segment s;
    s.type = cur_type_;
    s.vx = cur_vx_;
    s.wz = cur_wz_;
    s.duration_s = (steady_.now() - cur_start_).seconds();
    s.sonar_start = cur_sonar_;
    s.sonar_end = sonar();
    if (s.duration_s >= 0.05) {
      macro_.segments.push_back(s);
      save();
    }
  }

  void start_segment(const std::string & type, double vx, double wz)
  {
    if (started_) {
      if (type == cur_type_ && vx == cur_vx_ && wz == cur_wz_) {return;}   // same command: same segment
      if (!cur_type_.empty()) {close_segment();}   // empty right after an emote
    } else if (type == "pausa") {
      return;   // nothing recorded before the first movement
    }
    started_ = true;
    cur_type_ = type;
    cur_vx_ = vx;
    cur_wz_ = wz;
    cur_start_ = steady_.now();
    cur_sonar_ = sonar();
    say("[" + std::to_string(macro_.segments.size() + 1) + "] " + type +
      (type == "pausa" ? "" : " (" + fmt(vx) + " m/s, " + fmt(wz) + " rad/s)"));
  }

  void start_emote()
  {
    if (!emote_client_->action_server_is_ready()) {
      say("El servidor de emotes no está listo: ¿robot en marcha (calleja start)?");
      return;
    }
    if (started_ && !cur_type_.empty()) {close_segment();}   // the pause before the climb is kept
    stop_robot();
    started_ = true;
    emote_active_ = true;
    emote_done_ = false;
    emote_name_ = climb_emote_;
    emote_start_ = steady_.now();
    goal_.reset();
    ExecuteEmote::Goal goal;
    goal.emote_name = emote_name_;
    rclcpp_action::Client<ExecuteEmote>::SendGoalOptions opts;
    opts.goal_response_callback = [this](const GoalHandle::SharedPtr & g) {
        goal_ = g;
        if (!g) {emote_done_ = true; emote_code_ = rclcpp_action::ResultCode::ABORTED; emote_msg_ = "rechazado";}
      };
    opts.result_callback = [this](const GoalHandle::WrappedResult & r) {
        emote_done_ = true;
        emote_code_ = r.code;
        emote_msg_ = r.result ? r.result->message : "";
      };
    emote_client_->async_send_goal(goal, opts);
    say("[" + std::to_string(macro_.segments.size() + 1) + "] emote " + emote_name_ + " (x cancela)");
  }

  void on_emote_done()
  {
    emote_active_ = false;
    Segment s;
    s.type = "emote";
    s.emote = emote_name_;
    s.duration_s = (steady_.now() - emote_start_).seconds();
    s.result = emote_code_ == rclcpp_action::ResultCode::SUCCEEDED ? "ok" :
      emote_code_ == rclcpp_action::ResultCode::CANCELED ? "cancelado" : "fallo";
    if (emote_msg_ != "rechazado") {
      macro_.segments.push_back(s);
      save();
    }
    say("    emote " + s.result + " (" + emote_msg_ + ", " + fmt(s.duration_s) + " s)" +
      (s.result == "ok" ? "" : ": queda en la grabación como '" + s.result +
      "'; play se negará hasta que lo edites o lo borres"));
    // After the emote the robot is stopped: a pause segment starts.
    cur_type_ = "";
    start_segment("pausa", 0.0, 0.0);
  }

  void tick()
  {
    if (finished_) {return;}
    if (g_hangup) {
      finish();
      rclcpp::shutdown();
      return;
    }
    if (emote_active_ && emote_done_) {on_emote_done();}

    char c = 0;
    while (::read(STDIN_FILENO, &c, 1) == 1) {
      if (c == 'f' || c == 'F') {
        finish();
        rclcpp::shutdown();
        return;
      }
      if (emote_active_) {
        if (c == 'x' || c == 'X') {
          if (goal_) {emote_client_->async_cancel_goal(goal_); say("    cancelando el emote...");}
        } else {
          say("    emote en curso: solo x (cancelar) o f (terminar)");
        }
        continue;
      }
      if (confirm_climb_) {
        confirm_climb_ = false;
        if (c == 's' || c == 'S' || c == 'y' || c == 'Y') {start_emote();} else {say("    subida cancelada");}
        continue;
      }
      switch (c) {
        case 'i': start_segment("avanzar", linear_, 0.0); break;
        case ',': start_segment("retroceder", -linear_, 0.0); break;
        case 'j': start_segment("girar_izq", 0.0, angular_); break;
        case 'l': start_segment("girar_der", 0.0, -angular_); break;
        case 'k': case ' ': start_segment("pausa", 0.0, 0.0); break;
        case 'q': case 'z': {
            const double f = c == 'q' ? 1.1 : 1.0 / 1.1;
            linear_ *= f;
            angular_ *= f;
            say("    velocidad " + fmt(linear_) + " m/s, " + fmt(angular_) + " rad/s (desde el siguiente tramo)");
            break;
          }
        case 'e': case 'E':
          confirm_climb_ = true;
          say("    ¿Subida " + climb_emote_ + "? s = sí, otra tecla = no");
          break;
        default: break;
      }
    }
    if (!emote_active_ && started_) {
      // The FTG stops if cmd_vel is silent for twist_timeout_s: send the current command at 20 Hz.
      publish(cur_type_ == "pausa" ? 0.0 : cur_vx_, cur_type_ == "pausa" ? 0.0 : cur_wz_);
    }
  }

  using GoalHandle = rclcpp_action::ClientGoalHandle<ExecuteEmote>;

  std::string file_, climb_emote_;
  double linear_, angular_;
  stair_climber_macro::Macro macro_;

  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub_;
  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr range_sub_;
  rclcpp_action::Client<ExecuteEmote>::SharedPtr emote_client_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::Clock steady_{RCL_STEADY_TIME};

  double range_{std::nan("")};
  rclcpp::Time range_time_{0, 0, RCL_STEADY_TIME};

  bool started_{false}, finished_{false}, confirm_climb_{false};
  std::string cur_type_;
  double cur_vx_{0.0}, cur_wz_{0.0}, cur_sonar_{std::nan("")};
  rclcpp::Time cur_start_{0, 0, RCL_STEADY_TIME};

  bool emote_active_{false};
  std::atomic<bool> emote_done_{false};
  rclcpp_action::ResultCode emote_code_{rclcpp_action::ResultCode::UNKNOWN};
  std::string emote_name_, emote_msg_;
  rclcpp::Time emote_start_{0, 0, RCL_STEADY_TIME};
  GoalHandle::SharedPtr goal_;

  termios saved_{};
  bool raw_{false};
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  std::signal(SIGHUP, on_hangup);   // SSH closed: save and stop the robot
  std::signal(SIGPIPE, SIG_IGN);
  std::shared_ptr<MacroTeleop> node;
  try {
    node = std::make_shared<MacroTeleop>();
  } catch (const std::exception & e) {
    std::fprintf(stderr, "macro_teleop: %s\n", e.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::spin(node);   // ends with f, Ctrl+C (SIGINT) or SIGTERM
  node->finish();       // after Ctrl+C: stop and save (the publisher may be gone; the FTG stops by itself 0.6 s later)
  rclcpp::shutdown();
  return 0;
}
