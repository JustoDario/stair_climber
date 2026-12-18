// Climb tuner: plays the stair climb phase by phase so that each phase can be tuned on the real robot.
//
// It replaces the FTG (like lsrc's gait_tuner): the kinematic translator asks it for the next step and it answers
// with up to `chunk_s` seconds of the phase being played, or with "hold" when there is nothing to do. The phases and
// their parameters are those of ClimbRecipe (climb_recipe.hpp); they are ROS parameters (fase.<fase>.<parametro>,
// comun.<parametro>, editados.<fase>) that the GUI on the laptop changes. "guardar" writes them to `recipe_file`
// and the whole climb as the emote `emote_name` into `emotes_file` (nothing is saved until then).
//
// Commands (String on climb_tuner/command):
//   ir_inicio K           move the feet slowly to the start pose of phase K (0 = first)
//   ejecutar K            play phase K (the feet must be at its start pose)
//   ejecutar_desde K [pausa]  play phases K..last; with "pausa", wait for "continuar" after each phase
//   continuar | parar
// Before playing, every point is checked with the leg IK and the joint limits of robot_description.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <deque>
#include <fstream>
#include <iomanip>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "lsrc_interfaces/msg/step.hpp"
#include "lsrc_interfaces/srv/get_step.hpp"
#include "lsrc_mov_control/leg_ik.hpp"
#include "lsrc_mov_control/robot_config.hpp"
#include "pluginlib/class_loader.hpp"
#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/bool.hpp"
#include "std_msgs/msg/string.hpp"
#include "std_srvs/srv/trigger.hpp"
#include "urdf/model.h"

#include "stair_climber_locomotion/climb_recipe.hpp"

namespace stair_climber_locomotion
{

using lsrc_interfaces::msg::Step;
using lsrc_interfaces::msg::StepPoint;
using lsrc_interfaces::srv::GetStep;
using std::placeholders::_1;
using std::placeholders::_2;
using namespace std::chrono_literals;

namespace
{

std::vector<double> to_vector(const rclcpp::ParameterValue & v)
{
  switch (v.get_type()) {
    case rclcpp::ParameterType::PARAMETER_DOUBLE: return {v.get<double>()};
    case rclcpp::ParameterType::PARAMETER_INTEGER: return {static_cast<double>(v.get<int64_t>())};
    case rclcpp::ParameterType::PARAMETER_DOUBLE_ARRAY: return v.get<std::vector<double>>();
    case rclcpp::ParameterType::PARAMETER_INTEGER_ARRAY: {
        std::vector<double> out;
        for (auto i : v.get<std::vector<int64_t>>()) {out.push_back(static_cast<double>(i));}
        return out;
      }
    default: throw std::invalid_argument("tiene que ser un número o una lista de números");
  }
}

std::string json_escape(const std::string & s)
{
  std::string out;
  for (char c : s) {
    if (c == '"' || c == '\\') {out += '\\';}
    out += (c == '\n') ? ' ' : c;
  }
  return out;
}

}  // namespace

class ClimbTuner : public rclcpp::Node
{
public:
  explicit ClimbTuner(const rclcpp::NodeOptions & options = rclcpp::NodeOptions())
  : Node("climb_tuner", options), ik_loader_("lsrc_mov_control", "lsrc_mov_control::LegIK")
  {
    robot_ = lsrc_mov_control::load_robot_config(*this);
    if (robot_.n_legs() != 2) {throw std::runtime_error("climb_tuner is for the 2 legs of Calleja");}
    ik_ = ik_loader_.createSharedInstance(declare_parameter<std::string>("ik_plugin", ""));
    ik_->initialize(*this, robot_);

    recipe_file_ = declare_parameter<std::string>("recipe_file", "");
    emotes_file_ = declare_parameter<std::string>("emotes_file", "");
    emote_name_ = declare_parameter<std::string>("emote_name", "climb_178_real");
    log_file_ = declare_parameter<std::string>("log_file", "");
    chunk_s_ = declare_parameter("chunk_s", 1.0);
    goto_speed_ = declare_parameter("goto_speed_mm_s", 20.0);
    speed_ = declare_parameter("velocidad", 1.0);
    velocity_margin_ = declare_parameter("joint_velocity_margin", 0.9);
    declare_recipe_parameters();
    param_cb_ = add_on_set_parameters_callback(std::bind(&ClimbTuner::on_set_parameters, this, _1));

    description_sub_ = create_subscription<std_msgs::msg::String>(
      declare_parameter<std::string>("robot_description_topic", "/robot_description"),
      rclcpp::QoS(1).transient_local(), std::bind(&ClimbTuner::on_robot_description, this, _1));
    command_sub_ = create_subscription<std_msgs::msg::String>(
      "climb_tuner/command", 10, std::bind(&ClimbTuner::on_command, this, _1));
    note_sub_ = create_subscription<std_msgs::msg::String>(
      "climb_tuner/nota", 10, std::bind(&ClimbTuner::on_note, this, _1));
    state_pub_ = create_publisher<std_msgs::msg::String>("climb_tuner/state", 10);
    enabled_pub_ = create_publisher<std_msgs::msg::Bool>(
      declare_parameter<std::string>("movement_enabled_topic", "movement_enabled"),
      rclcpp::QoS(rclcpp::KeepLast(1)).transient_local());
    get_step_srv_ = create_service<GetStep>(
      declare_parameter<std::string>("ftg_get_step_service", "ftg/get_step"),
      std::bind(&ClimbTuner::provide_step, this, _1, _2));
    save_srv_ = create_service<std_srvs::srv::Trigger>(
      "climb_tuner/guardar", std::bind(&ClimbTuner::save, this, _1, _2));
    state_timer_ = create_wall_timer(250ms, std::bind(&ClimbTuner::on_timer, this));

    std_msgs::msg::Bool enabled;
    enabled.data = true;
    enabled_pub_->publish(enabled);
    RCLCPP_INFO(get_logger(), "Climb tuner ready: %zu phases. Recipe: %s. Emote '%s' -> %s",
      ClimbRecipe::phases().size(), recipe_file_.empty() ? "(not saved)" : recipe_file_.c_str(),
      emote_name_.c_str(), emotes_file_.empty() ? "(not saved)" : emotes_file_.c_str());
  }

private:
  struct Segment
  {
    std::vector<EmotePoint> points;  // times from the start of the segment
    int phase{-1};                   // -1: move to a start pose
    bool pause_after{false};
  };

  // ---------------- Parameters ----------------

  void declare_recipe_parameters()
  {
    auto declare = [this](const std::string & ros_name, const std::string & recipe_name, const ParamSpec & s) {
        rcl_interfaces::msg::ParameterDescriptor d;
        std::ostringstream os;
        os << s.unit << "|" << s.min << "|" << s.max << "|" << (s.integer ? "entero" : "") << "|"
           << (s.is_list() ? "lista" : "") << "|" << s.help;
        d.description = os.str();
        d.dynamic_typing = true;
        const auto value = s.is_list() ? rclcpp::ParameterValue(s.def) :
          rclcpp::ParameterValue(s.def.front());
        const auto err = recipe_.set(recipe_name, to_vector(declare_parameter(ros_name, value, d)));
        if (!err.empty()) {throw std::runtime_error("recipe_file: " + err);}
      };
    for (const auto & s : ClimbRecipe::common()) {declare("comun." + s.name, "comun." + s.name, s);}
    for (size_t k = 0; k < ClimbRecipe::phases().size(); ++k) {
      const auto & ph = ClimbRecipe::phases()[k];
      for (const auto & s : ph.params) {declare("fase." + ph.name + "." + s.name, ph.name + "." + s.name, s);}
      rcl_interfaces::msg::ParameterDescriptor d;
      d.description = "Keyframes editados a mano: [índice, t, x_izq, apertura_izq, z_izq, x_der, apertura_der, z_der]...";
      d.dynamic_typing = true;
      const auto flat = declare_parameter("editados." + ph.name, rclcpp::ParameterValue(std::vector<double>{}), d);
      const auto err = apply_overrides(recipe_, k, to_vector(flat));
      if (!err.empty()) {throw std::runtime_error("recipe_file: " + err);}
    }
  }

  static std::string apply_overrides(ClimbRecipe & r, size_t k, const std::vector<double> & flat)
  {
    if (flat.size() % 8 != 0) {return "editados: hacen falta grupos de 8 valores";}
    r.clear_overrides(k);
    for (size_t i = 0; i < flat.size(); i += 8) {
      if (flat[i] < 1 || flat[i] != std::floor(flat[i])) {return "editados: el índice tiene que ser un entero >= 1";}
      r.set_override(k, static_cast<size_t>(flat[i]),
        Keyframe{flat[i + 1], {flat[i + 2], flat[i + 3], flat[i + 4]}, {flat[i + 5], flat[i + 6], flat[i + 7]}});
    }
    return "";
  }

  rcl_interfaces::msg::SetParametersResult on_set_parameters(const std::vector<rclcpp::Parameter> & params)
  {
    rcl_interfaces::msg::SetParametersResult result;
    result.successful = true;
    std::lock_guard<std::mutex> lock(mtx_);
    ClimbRecipe updated = recipe_;
    double speed = speed_;
    for (const auto & p : params) {
      const std::string & n = p.get_name();
      std::string err;
      try {
        if (n.rfind("fase.", 0) == 0) {
          err = updated.set(n.substr(5), to_vector(p.get_parameter_value()));
        } else if (n.rfind("comun.", 0) == 0) {
          err = updated.set(n, to_vector(p.get_parameter_value()));
        } else if (n.rfind("editados.", 0) == 0) {
          const auto & ph = ClimbRecipe::phases();
          const auto it = std::find_if(ph.begin(), ph.end(), [&](const auto & s) {return s.name == n.substr(9);});
          err = it == ph.end() ? "fase desconocida" :
            apply_overrides(updated, it - ph.begin(), to_vector(p.get_parameter_value()));
        } else if (n == "velocidad") {
          speed = p.as_double();
          if (speed < 0.2 || speed > 1.0) {err = "velocidad tiene que estar en [0.2, 1.0]";}
        }
      } catch (const std::exception & e) {
        err = n + ": " + e.what();
      }
      if (!err.empty()) {
        result.successful = false;
        result.reason = err;
        return result;
      }
    }
    recipe_ = updated;
    speed_ = speed;
    return result;
  }

  // ---------------- Robot description: limits and speeds ----------------

  void on_robot_description(const std_msgs::msg::String::ConstSharedPtr msg)
  {
    urdf::Model model;
    if (!model.initString(msg->data)) {
      RCLCPP_ERROR(get_logger(), "Could not parse robot_description: points are not checked against the limits");
      return;
    }
    std::lock_guard<std::mutex> lock(mtx_);
    limits_.clear();
    for (const auto & name : robot_.all_joints()) {
      const auto j = model.getJoint(name);
      if (!j || !j->limits) {
        RCLCPP_ERROR(get_logger(), "Joint %s has no limits in robot_description", name.c_str());
        limits_.clear();
        return;
      }
      limits_.push_back({j->limits->lower, j->limits->upper, j->limits->velocity});
    }
    RCLCPP_INFO(get_logger(), "Joint limits loaded from robot_description");
  }

  // Every point reachable and inside the limits; returns the first problem or "". Too fast joints only warn.
  std::string validate(const std::vector<EmotePoint> & pts, const std::vector<double> & from, std::string & warning)
  {
    if (limits_.empty()) {return "todavía no ha llegado robot_description (límites de los joints)";}
    const auto joints = robot_.all_joints();
    std::vector<double> prev_q;
    double prev_t = 0.0, worst = 0.0;
    std::string worst_joint;
    std::vector<EmotePoint> all{EmotePoint{0.0, from}};
    all.insert(all.end(), pts.begin(), pts.end());
    for (const auto & p : all) {
      std::vector<double> q;
      for (const auto & leg : robot_.legs) {
        std::vector<double> lq(3, 0.0);
        const auto * f = &p.positions[leg.index * 3];
        if (!ik_->solve(leg, f[0], f[1], f[2], lq)) {
          std::ostringstream os;
          os << std::fixed << std::setprecision(1) << "t " << p.t << " s: la pierna " << leg.name
             << " no llega a [" << f[0] << ", " << f[1] << ", " << f[2] << "] mm";
          return os.str();
        }
        q.insert(q.end(), lq.begin(), lq.end());
      }
      for (size_t j = 0; j < q.size(); ++j) {
        if (q[j] < limits_[j].lower - 1e-3 || q[j] > limits_[j].upper + 1e-3) {
          std::ostringstream os;
          os << std::fixed << std::setprecision(3) << "t " << std::setprecision(1) << p.t << " s: " << joints[j]
             << " = " << std::setprecision(3) << q[j] << " rad, fuera de [" << limits_[j].lower << ", "
             << limits_[j].upper << "]";
          return os.str();
        }
        if (!prev_q.empty() && p.t > prev_t && limits_[j].velocity > 0.0) {
          const double ratio = std::abs(q[j] - prev_q[j]) / ((p.t - prev_t) / speed_) / limits_[j].velocity;
          if (ratio > worst) {worst = ratio; worst_joint = joints[j];}
        }
      }
      prev_q = q;
      prev_t = p.t;
    }
    warning.clear();
    if (worst > velocity_margin_) {
      std::ostringstream os;
      os << worst_joint << " va al " << std::lround(100 * worst) << " % de su velocidad máxima: el KT alargará esos tramos";
      warning = os.str();
    }
    return "";
  }

  // ---------------- Commands ----------------

  std::vector<double> to_positions(const Keyframe & k) const
  {
    const double yl = recipe_.scalar("comun.ref_y_izq"), yr = recipe_.scalar("comun.ref_y_der");
    return {k.left.x, yl + k.left.dy, k.left.z, k.right.x, yr - k.right.dy, k.right.z};
  }

  double distance(const std::vector<double> & a, const std::vector<double> & b) const
  {
    double d = 0.0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {d = std::max(d, std::abs(a[i] - b[i]));}
    return d;
  }

  void on_command(const std_msgs::msg::String::ConstSharedPtr msg)
  {
    std::lock_guard<std::mutex> lock(mtx_);
    std::istringstream in(msg->data);
    std::string cmd, opt;
    long k = -1;
    in >> cmd >> k >> opt;
    const long n = static_cast<long>(ClimbRecipe::phases().size());
    if (cmd == "parar") {
      queue_.clear();
      playing_ = Segment{};
      paused_ = false;
      report("Parado");
      return;
    }
    if (cmd == "continuar") {
      paused_ = false;
      report("");
      return;
    }
    if (busy()) {
      report("Ocupado: espera a que acabe o pulsa PARAR");
      return;
    }
    if (k < 0 || k >= n) {
      report("Fase fuera de rango");
      return;
    }
    const auto start = to_positions(recipe_.phase_start(k));
    std::string warning;
    if (cmd == "ir_inicio") {
      // Cosine move at goto_speed_mm_s (at least 1.5 s), one point every dt.
      const double dt = recipe_.scalar("comun.dt");
      const double dur = std::max(1.5, distance(last_, start) / goto_speed_);
      Segment s;
      const int steps = std::max(1, static_cast<int>(std::ceil(dur / dt)));
      for (int i = 1; i <= steps; ++i) {
        const double u = static_cast<double>(i) / steps, w = 0.5 * (1.0 - std::cos(M_PI * u));
        EmotePoint p{u * dur, {}};
        for (size_t j = 0; j < start.size(); ++j) {p.positions.push_back(last_[j] + w * (start[j] - last_[j]));}
        s.points.push_back(p);
      }
      const auto err = validate(s.points, last_, warning);
      if (!err.empty()) {report("No se puede ir al inicio: " + err); return;}
      queue_.push_back(s);
      report("Yendo al inicio de " + ClimbRecipe::phases()[k].title);
      return;
    }
    if (cmd != "ejecutar" && cmd != "ejecutar_desde") {
      report("Orden desconocida: " + msg->data);
      return;
    }
    if (distance(last_, start) > 2.0) {
      report("Los pies no están en el inicio de " + ClimbRecipe::phases()[k].title + ": pulsa \"Ir al inicio\"");
      return;
    }
    const long last = cmd == "ejecutar" ? k : n - 1;
    std::deque<Segment> segments;
    std::vector<double> from = last_;
    for (long f = k; f <= last; ++f) {
      Segment s;
      s.phase = static_cast<int>(f);
      s.pause_after = opt == "pausa" && f < last;
      s.points = recipe_.densify(recipe_.phase_keyframes(f), recipe_.scalar("comun.dt"));
      const auto err = validate(s.points, from, warning);
      if (!err.empty()) {report(ClimbRecipe::phases()[f].title + ": " + err); return;}
      from = s.points.back().positions;
      segments.push_back(s);
    }
    queue_ = segments;
    report(warning.empty() ? "" : "Aviso: " + warning);
    RCLCPP_INFO(get_logger(), "Playing phases %ld..%ld%s", k, last, opt == "pausa" ? " (pausing after each)" : "");
  }

  bool busy() const {return !queue_.empty() || !playing_.points.empty();}

  void report(const std::string & m)
  {
    message_ = m;
    if (!m.empty()) {RCLCPP_INFO(get_logger(), "%s", m.c_str());}
  }

  // ---------------- Steps for the KT ----------------

  void provide_step(const std::shared_ptr<GetStep::Request> req, std::shared_ptr<GetStep::Response> res)
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (last_.size() != 6) {
      if (req->current_leg_positions.size() == 6) {
        last_.assign(req->current_leg_positions.begin(), req->current_leg_positions.end());
      } else {
        last_ = to_positions(recipe_.phase_start(0));
      }
    }
    Step step;
    if (playing_.points.empty() && !paused_ && !queue_.empty()) {
      playing_ = queue_.front();
      queue_.pop_front();
      index_ = 0;
      played_t_ = 0.0;
      current_phase_ = playing_.phase;
    }
    if (playing_.points.empty() || paused_) {
      step.no_movement = true;
      StepPoint p;
      p.positions.assign(last_.begin(), last_.end());
      p.time_from_start = rclcpp::Duration::from_seconds(0.25);
      step.points.push_back(p);
    } else {
      step.no_movement = false;
      const double t0 = played_t_;
      while (index_ < playing_.points.size() && (step.points.empty() || playing_.points[index_].t - t0 <= chunk_s_ + 1e-6)) {
        const auto & e = playing_.points[index_++];
        StepPoint p;
        p.positions.assign(e.positions.begin(), e.positions.end());
        p.time_from_start = rclcpp::Duration::from_seconds((e.t - t0) / speed_);
        step.points.push_back(p);
        played_t_ = e.t;
        last_ = e.positions;
      }
      if (index_ >= playing_.points.size()) {
        if (playing_.phase >= 0) {
          done_phase_ = playing_.phase;
          RCLCPP_INFO(get_logger(), "Phase %d done", playing_.phase);
        }
        paused_ = playing_.pause_after;
        playing_ = Segment{};
      }
    }
    step.header.stamp = now();
    res->step = step;
    res->available = true;
  }

  // ---------------- State, saving and notes ----------------

  void on_timer()
  {
    std::lock_guard<std::mutex> lock(mtx_);
    publish_state();
  }

  void publish_state()
  {
    // At the start of which phase are the feet (-1: none)
    int at_start = -1;
    for (size_t k = 0; k < ClimbRecipe::phases().size() && last_.size() == 6; ++k) {
      if (distance(last_, to_positions(recipe_.phase_start(k))) <= 2.0) {at_start = static_cast<int>(k); break;}
    }
    double total = 0.0, done = 0.0;
    if (!playing_.points.empty()) {total = playing_.points.back().t; done = played_t_;}
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << "{\"estado\": \""
       << (paused_ ? "pausa" : playing_.points.empty() && queue_.empty() ? "parado" :
          current_phase_ < 0 ? "yendo_al_inicio" : "ejecutando")
       << "\", \"fase\": " << current_phase_ << ", \"t\": " << done << ", \"t_total\": " << total
       << ", \"en_inicio_de\": " << at_start << ", \"ultima_fase_hecha\": " << done_phase_
       << ", \"limites\": " << (limits_.empty() ? "false" : "true") << ", \"duraciones\": [";
    for (size_t k = 0; k < ClimbRecipe::phases().size(); ++k) {
      os << (k ? ", " : "") << recipe_.phase_keyframes(k).back().t;
    }
    os << "], \"mensaje\": \"" << json_escape(message_) << "\"}";
    std_msgs::msg::String m;
    m.data = os.str();
    state_pub_->publish(m);
  }

  std::string header() const
  {
    const std::time_t t = std::time(nullptr);
    std::ostringstream os;
    os << "Receta de la subida del robot real (stair_climber_locomotion climb_tuner), guardada el "
       << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M:%S") << ".\n"
       << "Fases y significado de cada parámetro: README de stair_climber_locomotion (calibrador de la subida).";
    return os.str();
  }

  std::string write_emote()
  {
    if (emotes_file_.empty()) {return "sin emotes_file: no se escribe el emote";}
    std::ifstream in(emotes_file_);
    if (!in) {return "no puedo leer " + emotes_file_;}
    std::stringstream text;
    text << in.rdbuf();
    const auto pts = recipe_.densify(recipe_.sequence(0, ClimbRecipe::phases().size() - 1),
        recipe_.scalar("comun.dt"));
    const std::time_t t = std::time(nullptr);
    std::ostringstream comment;
    comment << "Subida del robot real ajustada fase a fase con climb_tuner ("
            << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M") << "). Receta: config/climb_178_real.yaml.";
    if (!write_file(emotes_file_, replace_emote(text.str(), emote_name_, pts, comment.str()))) {
      return "no puedo escribir " + emotes_file_;
    }
    std::ostringstream ok;
    ok << "emote " << emote_name_ << " (" << pts.size() << " puntos, " << std::fixed << std::setprecision(1)
       << pts.back().t << " s) en " << emotes_file_;
    return ok.str();
  }

  bool write_file(const std::string & path, const std::string & text)
  {
    std::ofstream f(path);
    f << text;
    f.close();
    if (!f) {
      RCLCPP_ERROR(get_logger(), "Could not write %s", path.c_str());
      return false;
    }
    return true;
  }

  void save(const std::shared_ptr<std_srvs::srv::Trigger::Request>, std::shared_ptr<std_srvs::srv::Trigger::Response> res)
  {
    std::lock_guard<std::mutex> lock(mtx_);
    const bool recipe_ok = recipe_file_.empty() || write_file(recipe_file_, recipe_to_yaml(recipe_, header()));
    const std::string emote = write_emote();
    res->success = recipe_ok && emote.rfind("emote ", 0) == 0;
    res->message = (recipe_ok ? "receta en " + (recipe_file_.empty() ? std::string("(ningún fichero)") : recipe_file_) :
      "no se pudo escribir la receta") + "; " + emote;
    RCLCPP_INFO(get_logger(), "Saved: %s", res->message.c_str());
  }

  // A note from the GUI ("OK"/"FALLO" + text) is appended to the log with the parameters of the phase.
  void on_note(const std_msgs::msg::String::ConstSharedPtr msg)
  {
    if (log_file_.empty()) {return;}
    std::lock_guard<std::mutex> lock(mtx_);
    const std::time_t t = std::time(nullptr);
    std::ostringstream os;
    os << "- fecha: '" << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M:%S") << "'\n  fase: "
       << (done_phase_ >= 0 ? ClimbRecipe::phases()[done_phase_].name : std::string("ninguna"))
       << "\n  velocidad: " << speed_ << "\n  nota: '" << json_escape(msg->data) << "'\n";
    if (done_phase_ >= 0) {
      const auto & ph = ClimbRecipe::phases()[done_phase_];
      os << "  parametros: {";
      bool first = true;
      for (const auto & s : ph.params) {
        os << (first ? "" : ", ") << s.name << ": [";
        const auto & v = recipe_.get(ph.name + "." + s.name);
        for (size_t i = 0; i < v.size(); ++i) {os << (i ? ", " : "") << v[i];}
        os << "]";
        first = false;
      }
      os << "}\n";
    }
    std::ofstream f(log_file_, std::ios::app);
    f << os.str();
  }

  struct Limit
  {
    double lower, upper, velocity;
  };

  pluginlib::ClassLoader<lsrc_mov_control::LegIK> ik_loader_;
  std::shared_ptr<lsrc_mov_control::LegIK> ik_;
  lsrc_mov_control::RobotConfig robot_;
  std::mutex mtx_;
  ClimbRecipe recipe_;
  std::vector<Limit> limits_;
  std::vector<double> last_;
  std::deque<Segment> queue_;
  Segment playing_;
  size_t index_{0};
  double played_t_{0.0};
  int current_phase_{-1}, done_phase_{-1};
  bool paused_{false};
  double chunk_s_, goto_speed_, speed_, velocity_margin_;
  std::string recipe_file_, emotes_file_, emote_name_, log_file_, message_;
  OnSetParametersCallbackHandle::SharedPtr param_cb_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr description_sub_, command_sub_, note_sub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Publisher<std_msgs::msg::Bool>::SharedPtr enabled_pub_;
  rclcpp::Service<GetStep>::SharedPtr get_step_srv_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr save_srv_;
  rclcpp::TimerBase::SharedPtr state_timer_;
};

}  // namespace stair_climber_locomotion

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<stair_climber_locomotion::ClimbTuner>());
  rclcpp::shutdown();
  return 0;
}
