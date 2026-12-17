// servo_post_calibration: GUI of the servo post-calibration of the real robot (after the mount calibration of
// servo_calibration). Runs on the laptop, with RViz showing the digital twin (URDF). The robot runs
// robot.launch.py pulse_mode:=true (`calleja calib`): every command is a pulse in microseconds (300-2700 us) and
// pulse_watchdog sends every servo to 1500 us if this GUI stops publishing.
//
// 1. RANGES, servo by servo. From 1500 us the user lowers the pulse little by little until the safe mechanical end
//    (end A), then moves the twin until it looks like the real leg: (pulse_a, angle_a). The same with high pulses
//    (end B), and a check at 1500 us. The straight line through both ends replaces the 500-2500 us = 180 deg
//    assumption, and the ends become the URDF joint limits (config/servo_ranges.yaml of stair_climber_description).
// 2. FEET (fine tuning, needs the 6 ranges). Both legs go to the same foot position (IK of stair_climber_locomotion,
//    poses of calibration/fine_poses.yaml): on a flat table both feet must touch at once and look the same. A
//    trim per joint corrects what is left; it is saved as trim_rad.
//
// PARADA (space bar) sends every servo to 1500 us at once; SOLTAR turns every output off (servos limp).

#include <QApplication>
#include <QButtonGroup>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QShortcut>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <array>
#include <chrono>
#include <cmath>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include "lsrc_mov_control/leg_ik.hpp"
#include "lsrc_mov_control/robot_config.hpp"
#include "pluginlib/class_loader.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"
#include "stair_climber_bringup/servo_range.hpp"

namespace scb = stair_climber_bringup;

// Order of legs_position_controller (config/stair_climber_controllers_real.yaml)
static const std::vector<std::string> kNames = {"left_hip_joint", "left_femur_joint", "left_tibia_joint",
  "right_hip_joint", "right_femur_joint", "right_tibia_joint"};
static const char * kHuman[] = {"Cadera izquierda", "Fémur izquierdo", "Tibia izquierda",
  "Cadera derecha", "Fémur derecho", "Tibia derecha"};
constexpr int N = 6;

static double deg(double r) {return r * 180.0 / M_PI;}
static double rad(double d) {return d * M_PI / 180.0;}

struct Pose
{
  std::string name;
  std::array<double, 3> offset{};  // mm from each leg's standby: dx forward, dy outwards, dz up
};

class PostCalibration
{
public:
  enum class Step {SELECT, END_A, MATCH_A, END_B, MATCH_B, CENTER, DONE};

  explicit PostCalibration(rclcpp::Node::SharedPtr node, rclcpp::Node::SharedPtr ik_node)
  : node_(node), ik_node_(ik_node), ik_loader_("lsrc_mov_control", "lsrc_mov_control::LegIK")
  {
    ranges_file_ = node_->declare_parameter<std::string>("servo_ranges", "");
    const auto servo_config = node_->declare_parameter<std::string>("servo_config", "");
    const auto poses_file = node_->declare_parameter<std::string>("poses_file", "");
    ramp_ = node_->declare_parameter<double>("ramp_us_per_s", 200.0);
    pub_ = node_->create_publisher<std_msgs::msg::Float64MultiArray>(
      node_->declare_parameter<std::string>("command_topic", "/servo_post_calibration/pulses"), 10);
    twin_pub_ = node_->create_publisher<sensor_msgs::msg::JointState>(
      node_->declare_parameter<std::string>("twin_topic", "/twin/joint_states"), 10);
    // Robot side: in pulse_mode the joint state of each joint is the last pulse (open loop).
    js_sub_ = node_->create_subscription<sensor_msgs::msg::JointState>("/joint_states", 10,
        [this](const sensor_msgs::msg::JointState & m) {
          last_js_ = std::chrono::steady_clock::now();
          pulse_mode_ok_ = !m.position.empty() && m.position[0] > 50.0;  // radians are < 7
        });

    const YAML::Node cfg = YAML::LoadFile(servo_config)["servos"];
    for (int i = 0; i < N; ++i) {
      const YAML::Node s = cfg[kNames[i]];
      mount_[i] = {s["min_pulse_us"].as<double>(), s["max_pulse_us"].as<double>(), s["range_rad"].as<double>(),
        s["offset_rad"].as<double>(), s["inverted"].as<bool>()};
    }
    const auto saved = scb::load_servo_ranges(ranges_file_);
    for (int i = 0; i < N; ++i) {
      if (saved.count(kNames[i])) {range_[i] = saved.at(kNames[i]);}
    }
    for (const auto & p : YAML::LoadFile(poses_file)["poses"]) {
      const auto o = p["offset_mm"].as<std::vector<double>>();
      poses_.push_back({p["name"].as<std::string>(), {o.at(0), o.at(1), o.at(2)}});
    }
    robot_ = lsrc_mov_control::load_robot_config(*ik_node_);
    ik_ = ik_loader_.createSharedInstance(ik_node_->declare_parameter<std::string>("ik_plugin", ""));
    ik_->initialize(*ik_node_, robot_);

    target_.fill(scb::kPulseCenterUs);
    sent_.fill(scb::kPulseCenterUs);
    for (int i = 0; i < N; ++i) {twin_[i] = predicted(i, scb::kPulseCenterUs);}
    build_ui();
    select_joint(0);
    for (size_t k = 0; k < poses_.size(); ++k) {log_pose(k);}
  }

  QWidget & window() {return win_;}

  // 50 ms: ROS, ramps towards the targets, pulses and twin.
  void tick()
  {
    rclcpp::spin_some(node_);
    for (int i = 0; i < N; ++i) {sent_[i] = scb::ramp(sent_[i], target_[i], ramp_, 0.05);}
    // While looking for an end, the twin shows where the old mapping thinks the servo is (a first guess).
    if (tabs_->currentIndex() == 0 && (step_ == Step::END_A || step_ == Step::END_B)) {
      twin_[cur_] = predicted(cur_, sent_[cur_]);
    }
    std_msgs::msg::Float64MultiArray m;
    for (int i = 0; i < N; ++i) {m.data.push_back(released_ ? scb::kReleaseCommand : sent_[i]);}
    pub_->publish(m);
    sensor_msgs::msg::JointState js;
    js.header.stamp = node_->now();
    js.name = kNames;
    js.position.assign(twin_.begin(), twin_.end());
    twin_pub_->publish(js);
    if (++ticks_ % 10 == 0) {update_status();}
    refresh();
  }

private:
  // ---------- model ----------
  // Joint angle that a pulse gives, with the best mapping known so far (measured range, else servos.yaml).
  double predicted(int i, double pulse) const
  {
    return range_[i].valid() ? range_[i].angle(pulse) : mount_[i].angle(pulse);
  }
  double pulse_for(int i, double q) const
  {
    return range_[i].valid() ? range_[i].pulse(q) : mount_[i].pulse(q);
  }
  bool all_ranges() const
  {
    for (int i = 0; i < N; ++i) {if (!range_[i].valid()) {return false;}}
    return true;
  }

  // Joint angles of a fine-tuning pose (both legs); false if a leg cannot reach it.
  bool pose_joints(size_t k, std::array<double, N> & q, std::string & why) const
  {
    for (const auto & leg : robot_.legs) {
      const auto & o = poses_[k].offset;
      const double side = leg.is_left ? 1.0 : -1.0;
      std::vector<double> j(leg.joints.size());
      if (!ik_->solve(leg, leg.standby_mm[0] + o[0], leg.standby_mm[1] + side * o[1], leg.standby_mm[2] + o[2],
          j))
      {
        why = "la pierna " + leg.name + " no llega";
        return false;
      }
      for (size_t n = 0; n < j.size(); ++n) {
        const int i = index_of(leg.joints[n]);
        q[i] = j[n];
        if (range_[i].valid() && (j[n] < range_[i].lower() - 1e-3 || j[n] > range_[i].upper() + 1e-3)) {
          why += std::string(why.empty() ? "" : ", ") + kHuman[i] + " fuera de su rango";
        }
      }
    }
    return true;
  }
  static int index_of(const std::string & name)
  {
    for (int i = 0; i < N; ++i) {if (kNames[i] == name) {return i;}}
    throw std::runtime_error("unknown joint " + name);
  }
  void log_pose(size_t k) const
  {
    std::array<double, N> q{};
    std::string why;
    const bool ok = pose_joints(k, q, why);
    RCLCPP_INFO(node_->get_logger(), "Pose '%s': %s  q = [%.3f %.3f %.3f | %.3f %.3f %.3f] %s",
      poses_[k].name.c_str(), ok ? "OK" : "NO", q[0], q[1], q[2], q[3], q[4], q[5], why.c_str());
  }

  // ---------- UI ----------
  QPushButton * button(const QString & text, std::function<void()> f, const char * style = nullptr)
  {
    auto * b = new QPushButton(text);
    b->setFocusPolicy(Qt::NoFocus);  // the space bar is the emergency stop, never "click the focused button"
    if (style) {b->setStyleSheet(style);}
    QObject::connect(b, &QPushButton::clicked, f);
    return b;
  }

  void build_ui()
  {
    win_.setWindowTitle("Calleja: post-calibración de servos");
    auto * root = new QVBoxLayout(&win_);

    // Emergency bar, always visible
    auto * bar = new QHBoxLayout;
    bar->addWidget(button("PARADA (espacio): todos a 1500 µs", [this]() {stop();},
      "background:#c62828;color:white;font-weight:bold;font-size:16px;padding:10px"));
    bar->addWidget(button("SOLTAR (sin pulso)", [this]() {release();},
      "background:#6d4c41;color:white;font-weight:bold;padding:10px"));
    bar->addWidget(button("Reanudar (a 1500 µs)", [this]() {resume();}));
    root->addLayout(bar);
    status_ = new QLabel;
    root->addWidget(status_);
    auto * sc = new QShortcut(QKeySequence(Qt::Key_Space), &win_);
    QObject::connect(sc, &QShortcut::activated, [this]() {stop();});

    tabs_ = new QTabWidget;
    root->addWidget(tabs_);
    tabs_->addTab(build_ranges_tab(), "1. Rangos (servo a servo)");
    tabs_->addTab(build_feet_tab(), "2. Pies (ajuste fino)");
    QObject::connect(tabs_, &QTabWidget::currentChanged, [this](int t) {on_tab(t);});
    win_.resize(980, 640);
  }

  QWidget * build_ranges_tab()
  {
    auto * w = new QWidget;
    auto * h = new QHBoxLayout(w);
    auto * list = new QGroupBox("Servo");
    auto * lv = new QVBoxLayout(list);
    group_ = new QButtonGroup(w);
    for (int i = 0; i < N; ++i) {
      radio_[i] = new QRadioButton;
      radio_[i]->setFocusPolicy(Qt::NoFocus);
      group_->addButton(radio_[i], i);
      lv->addWidget(radio_[i]);
    }
    QObject::connect(group_, &QButtonGroup::idClicked, [this](int i) {select_joint(i);});
    lv->addStretch();
    lv->addWidget(button("Guardar rangos", [this]() {save(false);},
      "background:#2e7d32;color:white;font-weight:bold;padding:8px"));
    h->addWidget(list);

    auto * main = new QVBoxLayout;
    instr_ = new QLabel;
    instr_->setWordWrap(true);
    instr_->setMinimumHeight(110);
    QFont f = instr_->font();
    f.setPointSize(f.pointSize() + 2);
    instr_->setFont(f);
    main->addWidget(instr_);

    pulse_box_ = new QGroupBox("Pulso del servo real");
    auto * pg = new QGridLayout(pulse_box_);
    pulse_lbl_ = new QLabel;
    pulse_lbl_->setStyleSheet("font-size:20px;font-weight:bold");
    pg->addWidget(pulse_lbl_, 0, 0, 1, 6);
    int c = 0;
    for (int d : {-50, -10, -2, 2, 10, 50}) {
      pg->addWidget(button(QString("%1%2 µs").arg(d > 0 ? "+" : "").arg(d), [this, d]() {nudge_pulse(d);}), 1, c++);
    }
    main->addWidget(pulse_box_);

    twin_box_ = new QGroupBox("Gemelo digital (URDF, en RViz)");
    auto * tg = new QGridLayout(twin_box_);
    twin_lbl_ = new QLabel;
    twin_lbl_->setStyleSheet("font-size:20px;font-weight:bold");
    tg->addWidget(twin_lbl_, 0, 0, 1, 6);
    c = 0;
    for (double d : {-5.0, -1.0, -0.2, 0.2, 1.0, 5.0}) {
      tg->addWidget(button(QString("%1%2°").arg(d > 0 ? "+" : "").arg(d), [this, d]() {nudge_twin(d);}), 1, c++);
    }
    main->addWidget(twin_box_);

    auto * nav = new QHBoxLayout;
    next_ = button("", [this]() {next();}, "font-weight:bold;padding:8px");
    nav->addWidget(button("Repetir este servo", [this]() {select_joint(cur_);}));
    nav->addStretch();
    nav->addWidget(next_);
    main->addLayout(nav);
    result_ = new QLabel;
    result_->setWordWrap(true);
    main->addWidget(result_);
    main->addStretch();
    h->addLayout(main, 1);
    return w;
  }

  QWidget * build_feet_tab()
  {
    auto * w = new QWidget;
    auto * v = new QVBoxLayout(w);
    feet_instr_ = new QLabel(
      "Robot con la cabeza apoyada en una mesa plana. Elige una postura: las dos piernas van a la MISMA posición del "
      "pie (la derecha en espejo). Los dos pies tienen que tocar la mesa a la vez y quedar igual (mira desde atrás y "
      "desde un lado). Si no, corrige el servo que toque con su ajuste, en pasos pequeños, y comprueba las demás "
      "posturas: el ajuste tiene que valer en todas. Al acabar, «Guardar ajuste fino».");
    feet_instr_->setWordWrap(true);
    v->addWidget(feet_instr_);
    auto * pb = new QGroupBox("Posturas (calibration/fine_poses.yaml)");
    auto * pl = new QHBoxLayout(pb);
    for (size_t k = 0; k < poses_.size(); ++k) {
      pl->addWidget(button(QString::fromStdString(poses_[k].name), [this, k]() {go_pose(k);}));
    }
    v->addWidget(pb);
    pose_lbl_ = new QLabel;
    v->addWidget(pose_lbl_);
    auto * tb = new QGroupBox("Ajuste fino por servo (trim): el servo se mueve como si el comando fuera q + trim");
    auto * tg = new QGridLayout(tb);
    for (int i = 0; i < N; ++i) {
      tg->addWidget(new QLabel(kHuman[i]), i, 0);
      trim_lbl_[i] = new QLabel;
      trim_lbl_[i]->setMinimumWidth(110);
      tg->addWidget(trim_lbl_[i], i, 1);
      int c = 2;
      for (double d : {-1.0, -0.2, 0.2, 1.0}) {
        tg->addWidget(button(QString("%1%2°").arg(d > 0 ? "+" : "").arg(d), [this, i, d]() {nudge_trim(i, d);}), i,
          c++);
      }
    }
    v->addWidget(tb);
    auto * nav = new QHBoxLayout;
    nav->addStretch();
    nav->addWidget(button("Guardar ajuste fino", [this]() {save(true);},
      "background:#2e7d32;color:white;font-weight:bold;padding:8px"));
    v->addLayout(nav);
    v->addStretch();
    return w;
  }

  // ---------- phase 1: ranges ----------
  void select_joint(int i)
  {
    cur_ = i;
    radio_[i]->setChecked(true);
    step_ = Step::SELECT;
    work_ = range_[i];
    for (int k = 0; k < N; ++k) {target_[k] = scb::kPulseCenterUs;}
    twin_follow_robot();
  }

  // Twin = what the robot should look like with the current pulses.
  void twin_follow_robot()
  {
    for (int k = 0; k < N; ++k) {twin_[k] = predicted(k, target_[k]);}
  }

  void next()
  {
    const int i = cur_;
    switch (step_) {
      case Step::SELECT: step_ = Step::END_A; target_[i] = scb::kPulseCenterUs; break;
      case Step::END_A:
        work_.pulse_a = target_[i];
        twin_[i] = predicted(i, target_[i]);
        step_ = Step::MATCH_A;
        break;
      case Step::MATCH_A: work_.angle_a = twin_[i]; step_ = Step::END_B; target_[i] = scb::kPulseCenterUs; break;
      case Step::END_B:
        if (target_[i] <= work_.pulse_a + 100.0) {
          QMessageBox::warning(&win_, "Extremo B", "El extremo B tiene que estar en pulsos más altos que el A (sube "
            "con +).");
          return;
        }
        work_.pulse_b = target_[i];
        twin_[i] = predicted(i, target_[i]);
        step_ = Step::MATCH_B;
        break;
      case Step::MATCH_B: {
          work_.angle_b = twin_[i];
          if (std::abs(work_.angle_b - work_.angle_a) < rad(20.0)) {
            QMessageBox::warning(&win_, "Rango", "Los dos extremos del gemelo están a menos de 20°: repite este "
              "servo.");
            select_joint(i);
            return;
          }
          work_.calibrated = true;
          work_.trim = 0.0;  // a new range invalidates the fine tuning of this joint
          target_[i] = scb::kPulseCenterUs;
          twin_[i] = work_.angle(scb::kPulseCenterUs);
          step_ = Step::CENTER;
          break;
        }
      case Step::CENTER:
        work_.center = twin_[i];
        range_[i] = work_;
        step_ = Step::DONE;
        dirty_ = true;
        RCLCPP_INFO(node_->get_logger(), "%s: A %.0f us = %.2f deg, B %.0f us = %.2f deg, %.2f us/deg, "
          "center error %.2f deg", kNames[i].c_str(), work_.pulse_a, deg(work_.angle_a), work_.pulse_b,
          deg(work_.angle_b), work_.us_per_rad() * M_PI / 180.0, deg(work_.center_error()));
        break;
      case Step::DONE: select_joint((i + 1) % N); break;
    }
  }

  void nudge_pulse(int d)
  {
    if (released_ || (step_ != Step::END_A && step_ != Step::END_B)) {return;}
    // Each press moves the target from where the servo is going, never beyond the hard limits.
    target_[cur_] = std::clamp(target_[cur_] + d, scb::kPulseMinUs, scb::kPulseMaxUs);
  }

  void nudge_twin(double d)
  {
    if (step_ == Step::MATCH_A || step_ == Step::MATCH_B || step_ == Step::CENTER) {twin_[cur_] += rad(d);}
  }

  // ---------- phase 2: feet ----------
  void on_tab(int t)
  {
    stop_motion_to_center();
    if (t == 1 && !all_ranges()) {
      QMessageBox::warning(&win_, "Faltan rangos", "Primero hay que medir el rango de los 6 servos (pestaña 1).");
      tabs_->setCurrentIndex(0);
      return;
    }
    if (t == 0) {select_joint(cur_);}
    pose_ = -1;
  }

  void stop_motion_to_center()
  {
    for (int k = 0; k < N; ++k) {target_[k] = scb::kPulseCenterUs;}
    twin_follow_robot();
  }

  void go_pose(size_t k)
  {
    std::array<double, N> q{};
    std::string why;
    if (!pose_joints(k, q, why)) {
      QMessageBox::warning(&win_, "Postura", QString::fromStdString("No se puede: " + why));
      return;
    }
    pose_ = static_cast<int>(k);
    pose_q_ = q;
    pose_why_ = why;
    apply_pose();
  }

  void apply_pose()
  {
    if (pose_ < 0) {return;}
    for (int i = 0; i < N; ++i) {
      target_[i] = pulse_for(i, pose_q_[i]);  // range_[i].pulse() adds the trim
      twin_[i] = pose_q_[i];
    }
  }

  void nudge_trim(int i, double d)
  {
    range_[i].trim += rad(d);
    dirty_ = true;
    apply_pose();
  }

  // ---------- emergency ----------
  void stop()
  {
    released_ = false;
    target_.fill(scb::kPulseCenterUs);
    sent_.fill(scb::kPulseCenterUs);  // no ramp: at once
    pose_ = -1;
    if (tabs_->currentIndex() == 0) {select_joint(cur_);} else {twin_follow_robot();}
    RCLCPP_WARN(node_->get_logger(), "PARADA: every servo to 1500 us");
  }
  void release()
  {
    released_ = true;
    RCLCPP_WARN(node_->get_logger(), "SOLTAR: every servo output off");
  }
  void resume()
  {
    if (!released_) {return;}
    stop();
  }

  void save(bool trims)
  {
    if (trims && !all_ranges()) {return;}
    char date[32];
    const std::time_t t = std::time(nullptr);
    std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M", std::localtime(&t));
    std::map<std::string, scb::ServoRange> out;
    for (int i = 0; i < N; ++i) {out[kNames[i]] = range_[i];}
    try {
      scb::save_servo_ranges(ranges_file_, kNames, out, date);
    } catch (const std::exception & e) {
      QMessageBox::critical(&win_, "Guardar", e.what());
      return;
    }
    dirty_ = false;
    QMessageBox::information(&win_, "Guardado", QString("Guardado en %1.\n\nPara usarlo: copiarlo al robot (y "
      "subirlo al repo) y reiniciar el robot (calleja restart). Cambia los límites del URDF también en "
      "simulación.").arg(QString::fromStdString(ranges_file_)));
  }

  // ---------- refresh ----------
  void update_status()
  {
    const double age = std::chrono::duration<double>(std::chrono::steady_clock::now() - last_js_).count();
    QString s;
    if (age > 2.0) {
      s = "<b style='color:#c62828'>Robot: sin /joint_states (¿calleja calib en marcha? ¿red?)</b>";
    } else if (!pulse_mode_ok_) {
      s = "<b style='color:#c62828'>Robot: NO está en pulse_mode (calleja calib): los pulsos no le llegan</b>";
    } else {
      s = "<span style='color:#2e7d32'>Robot: OK (pulse_mode)</span>";
    }
    if (released_) {s += " &nbsp; <b style='color:#6d4c41'>SERVOS SUELTOS</b>";}
    if (dirty_) {s += " &nbsp; <i>cambios sin guardar</i>";}
    status_->setText(s);
  }

  void refresh()
  {
    for (int i = 0; i < N; ++i) {
      const auto & r = range_[i];
      radio_[i]->setText(QString("%1  %2").arg(kHuman[i]).arg(r.valid() ?
        QString("✔ %1°…%2°").arg(deg(r.lower()), 0, 'f', 1).arg(deg(r.upper()), 0, 'f', 1) : QString("—")));
      trim_lbl_[i]->setText(QString("%1°").arg(deg(r.trim), 0, 'f', 1));
    }
    const int i = cur_;
    pulse_lbl_->setText(QString("%1 µs (enviado %2 µs)").arg(target_[i], 0, 'f', 0).arg(sent_[i], 0, 'f', 0));
    twin_lbl_->setText(QString("%1°").arg(deg(twin_[i]), 0, 'f', 1));
    const bool pulse_on = step_ == Step::END_A || step_ == Step::END_B;
    const bool twin_on = step_ == Step::MATCH_A || step_ == Step::MATCH_B || step_ == Step::CENTER;
    pulse_box_->setEnabled(pulse_on);
    twin_box_->setEnabled(twin_on);
    const QString name = kHuman[i];
    switch (step_) {
      case Step::SELECT:
        instr_->setText(QString("<b>%1</b>: todos los servos a 1500 µs (90°). Robot en un soporte, con las piernas en el "
          "aire y la mano cerca de PARADA. Vas a buscar los dos topes reales de este servo.").arg(name));
        next_->setText("Empezar");
        break;
      case Step::END_A:
        instr_->setText(QString("<b>%1, extremo A</b>: baja el pulso (−) poco a poco hasta el tope real. Si zumba o "
          "choca, retrocede hasta que deje de zumbar: ese es el límite seguro. Límite duro: %2 µs.").arg(name)
          .arg(scb::kPulseMinUs));
        next_->setText("Este es el límite seguro (A)");
        break;
      case Step::MATCH_A:
        instr_->setText(QString("<b>%1, extremo A</b> (%2 µs): mueve el gemelo de RViz hasta que la pierna esté "
          "igual que la del robot.").arg(name).arg(work_.pulse_a, 0, 'f', 0));
        next_->setText("El gemelo coincide (A)");
        break;
      case Step::END_B:
        instr_->setText(QString("<b>%1, extremo B</b>: ahora sube el pulso (+) hasta el otro tope, igual que antes. "
          "Límite duro: %2 µs.").arg(name).arg(scb::kPulseMaxUs));
        next_->setText("Este es el límite seguro (B)");
        break;
      case Step::MATCH_B:
        instr_->setText(QString("<b>%1, extremo B</b> (%2 µs): mueve el gemelo hasta que coincida.").arg(name)
          .arg(work_.pulse_b, 0, 'f', 0));
        next_->setText("El gemelo coincide (B)");
        break;
      case Step::CENTER:
        instr_->setText(QString("<b>%1, comprobación</b>: el servo vuelve a 1500 µs y el gemelo va a donde dice la "
          "recta medida. Si no coinciden, ajusta el gemelo: así se ve si el servo no es lineal.").arg(name));
        next_->setText("El gemelo coincide (centro)");
        break;
      case Step::DONE: {
          const auto & r = range_[i];
          instr_->setText(QString("<b>%1</b>: medido. «Guardar rangos» al acabar los que quieras.").arg(name));
          result_->setText(QString("A %1 µs = %2°, B %3 µs = %4° → rango %5° (nominal 180°), %6 µs/°; en 1500 µs la "
            "recta se desvía %7°.").arg(r.pulse_a, 0, 'f', 0).arg(deg(r.angle_a), 0, 'f', 1).arg(r.pulse_b, 0, 'f', 0)
            .arg(deg(r.angle_b), 0, 'f', 1).arg(deg(std::abs(r.angle_b - r.angle_a)), 0, 'f', 1)
            .arg(std::abs(r.us_per_rad()) * M_PI / 180.0, 0, 'f', 2).arg(deg(r.center_error()), 0, 'f', 1));
          next_->setText("Siguiente servo");
          break;
        }
    }
    if (step_ != Step::DONE) {result_->clear();}
    if (pose_ >= 0) {
      pose_lbl_->setText(QString::fromStdString("Postura: " + poses_[pose_].name +
        (pose_why_.empty() ? "" : "  (ojo: " + pose_why_ + ")")));
    } else {
      pose_lbl_->setText("Postura: ninguna (servos a 1500 µs)");
    }
  }

  rclcpp::Node::SharedPtr node_, ik_node_;
  pluginlib::ClassLoader<lsrc_mov_control::LegIK> ik_loader_;
  std::shared_ptr<lsrc_mov_control::LegIK> ik_;
  lsrc_mov_control::RobotConfig robot_;
  rclcpp::Publisher<std_msgs::msg::Float64MultiArray>::SharedPtr pub_;
  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr twin_pub_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr js_sub_;
  std::chrono::steady_clock::time_point last_js_{};
  bool pulse_mode_ok_{false};

  std::string ranges_file_;
  double ramp_{200.0};
  std::array<scb::MountMap, N> mount_{};
  std::array<scb::ServoRange, N> range_{};
  std::vector<Pose> poses_;
  std::array<double, N> target_{}, sent_{}, twin_{}, pose_q_{};
  bool released_{false}, dirty_{false};
  int cur_{0}, pose_{-1};
  std::string pose_why_;
  Step step_{Step::SELECT};
  scb::ServoRange work_;
  unsigned ticks_{0};

  QWidget win_;
  QTabWidget * tabs_{nullptr};
  QLabel * status_{nullptr}, * instr_{nullptr}, * pulse_lbl_{nullptr}, * twin_lbl_{nullptr}, * result_{nullptr};
  QLabel * feet_instr_{nullptr}, * pose_lbl_{nullptr};
  QGroupBox * pulse_box_{nullptr}, * twin_box_{nullptr};
  QPushButton * next_{nullptr};
  QButtonGroup * group_{nullptr};
  std::array<QRadioButton *, N> radio_{};
  std::array<QLabel *, N> trim_lbl_{};
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  QApplication app(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("servo_post_calibration");
  // The IK and the leg geometry of stair_climber_locomotion: its parameters file is passed to this second node.
  const auto params = node->declare_parameter<std::string>("locomotion_params", "");
  rclcpp::NodeOptions opts;
  opts.arguments({"--ros-args", "--params-file", params});
  auto ik_node = std::make_shared<rclcpp::Node>("servo_post_calibration_ik", opts);
  PostCalibration gui(node, ik_node);
  gui.window().show();
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&gui]() {gui.tick();});
  timer.start(50);
  const int r = app.exec();
  rclcpp::shutdown();
  return r;
}
