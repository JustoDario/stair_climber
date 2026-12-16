// servo_calibration: GUI to mount and calibrate the 6 leg servos of the real robot, one by one.
//
// Runs with ros2_control in calibration mode (servo_calibration.launch.py): no offsets or inversion, so the joint
// command it sends to legs_position_controller is the raw servo angle. For each joint:
//   1. MOUNT      every servo at 90 deg; mount the horn so the leg looks like the image.
//   2. DIRECTION  the servo turns slowly from 90 deg towards a larger angle and comes back fast, in a loop; the user
//                 says if it turns like the arrow of the image (otherwise: inverted).
//   3. FINE       small corrections until the leg is exactly at 90 deg as in the image: that correction is offset_rad.
//   4. TRAVEL     with the calibration applied, the joint goes slowly between its URDF limits (poses.yaml).
// At the end it writes offset_rad and inverted of every joint in servo_config (the YAML of the real hardware).
//
// Two outputs:
//   - ROS 2 (default): Float64MultiArray to legs_position_controller (ros2_control + lsrc_hardware on the Raspberry).
//   - Serial (parameter serial_port, servo_calibration_arduino.launch.py): an Arduino Mega running
//     arduino/calleja_pca9685_slave drives the PCA9685. The GUI converts each raw servo angle to a pulse with the
//     min/max_pulse_us and range_rad of servo_config, exactly as lsrc_hardware does in calibration mode.
//
// Mapping of lsrc_hardware: servo = q + offset (or pi - (q + offset) if inverted). Commanding joint angle pi/2 + c with
// a zero offset puts the joint at pi/2 when the user is happy, so offset = c in both directions.

#include <QApplication>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSizePolicy>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <functional>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include <yaml-cpp/yaml.h>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

namespace fs = std::filesystem;

struct Joint
{
  std::string name;
  int channel{0};
  std::string board;
  double dir_test{0.4}, lower{0.0}, upper{M_PI};  // from poses.yaml (the poses of the images)
  double min_us{500}, max_us{2500}, range{M_PI};   // pulse mapping (servo_config), used by the serial output
  bool done{false}, inverted{false};
  double offset{0.0};
};

static const char * kNames[] = {"left_hip_joint", "left_femur_joint", "left_tibia_joint",
  "right_hip_joint", "right_femur_joint", "right_tibia_joint"};
static const char * kHuman[] = {"cadera (coxa) izquierda", "fémur izquierdo", "tibia izquierda",
  "cadera (coxa) derecha", "fémur derecho", "tibia derecha"};

static double deg(double r) {return r * 180.0 / M_PI;}
static double rad(double d) {return d * M_PI / 180.0;}

class Calibration
{
public:
  enum class Step {WELCOME, MOUNT, DIRECTION, FINE, TRAVEL, SUMMARY};

  explicit Calibration(rclcpp::Node::SharedPtr node)
  : node_(node)
  {
    config_ = node_->declare_parameter<std::string>("servo_config", "");
    images_ = node_->declare_parameter<std::string>("images_dir", "");
    speed_ = rad(node_->declare_parameter<double>("sweep_speed_deg_s", 15.0));
    // legs_position_controller (JointGroupPositionController): joint order of config/stair_climber_controllers_real.yaml
    const auto topic = node_->declare_parameter<std::string>("command_topic", "/legs_position_controller/commands");
    port_ = node_->declare_parameter<std::string>("serial_port", "");
    if (port_.empty()) {
      pub_ = node_->create_publisher<std_msgs::msg::Float64MultiArray>(topic, 10);
    } else {
      open_serial();
    }

    const YAML::Node cfg = YAML::LoadFile(config_);
    const YAML::Node poses = YAML::LoadFile(images_ + "/poses.yaml");
    for (int i = 0; i < 6; ++i) {
      Joint j;
      j.name = kNames[i];
      const auto s = cfg["servos"][j.name];
      j.channel = s["channel"].as<int>();
      j.board = s["board_address"].as<std::string>();
      j.min_us = s["min_pulse_us"].as<double>();
      j.max_us = s["max_pulse_us"].as<double>();
      j.range = s["range_rad"].as<double>();
      const auto p = poses["joints"][j.name];
      j.dir_test = p["direction_test_rad"].as<double>();
      j.lower = p["travel_lower_rad"].as<double>();
      j.upper = p["travel_upper_rad"].as<double>();
      joints_.push_back(j);
    }
    raw_.assign(6, M_PI / 2);
    sent_us_.assign(6, -1.0);
    build_ui();
    show_step(Step::WELCOME);
  }

  QWidget & window() {return win_;}

  // 50 ms: ROS callbacks, motion and command.
  void tick()
  {
    rclcpp::spin_some(node_);
    if (++ticks_ % 20 == 1) {update_link();}  // every second
    if (!paused_) {motion(0.05);}
    if (pub_) {
      std_msgs::msg::Float64MultiArray m;
      m.data = raw_;
      pub_->publish(m);
    } else {
      serial_tick();
    }
  }

  ~Calibration() {if (fd_ >= 0) {::close(fd_);}}

private:
  // Is legs_position_controller listening? With the GUI on the laptop (servo_calibration.launch.py robot:=false) it
  // depends on the network between the laptop and the Raspberry.
  // ---- Serial output (Arduino Mega + calleja_pca9685_slave) ----
  void open_serial()
  {
    fd_ = ::open(port_.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd_ < 0) {return;}  // retried every second; the GUI shows "no Arduino"
    termios t{};
    tcgetattr(fd_, &t);
    cfmakeraw(&t);
    cfsetispeed(&t, B115200);
    cfsetospeed(&t, B115200);
    t.c_cflag |= CLOCAL | CREAD;
    tcsetattr(fd_, TCSANOW, &t);
    tcflush(fd_, TCIOFLUSH);
    opened_at_ = std::chrono::steady_clock::now();
    rx_.clear();
    arduino_ok_ = false;
    sent_us_.assign(6, -1.0);  // opening the port resets the Mega: send everything again
  }

  void serial_send(const std::string & s)
  {
    if (fd_ < 0) {return;}
    if (::write(fd_, s.data(), s.size()) < 0) {  // unplugged
      RCLCPP_WARN(node_->get_logger(), "Serial write failed on %s: Arduino disconnected?", port_.c_str());
      ::close(fd_);
      fd_ = -1;
      arduino_ok_ = false;
    }
  }

  void serial_tick()
  {
    if (fd_ < 0) {
      if (ticks_ % 20 == 1) {open_serial();}
      return;
    }
    char buf[128];
    ssize_t n;
    while ((n = ::read(fd_, buf, sizeof(buf))) > 0) {rx_.append(buf, n);}
    for (size_t p; (p = rx_.find('\n')) != std::string::npos; ) {
      std::string l = rx_.substr(0, p);
      rx_.erase(0, p + 1);
      if (!l.empty() && l.back() == '\r') {l.pop_back();}
      const bool ready = l.rfind("READY", 0) == 0;
      if (ready || l.rfind("OK", 0) == 0) {
        if (ready) {
          RCLCPP_INFO(node_->get_logger(), "Arduino: %s", l.c_str());
          sent_us_.assign(6, -1.0);  // the Mega has just booted: every output is off
        }
        arduino_ok_ = true;
        pca_ok_ = l.back() == '1';
        last_reply_ = std::chrono::steady_clock::now();
      } else if (l.rfind("BOOT", 0) == 0) {
        RCLCPP_INFO(node_->get_logger(), "Arduino: %s", l.c_str());
      } else if (!l.empty()) {
        RCLCPP_WARN(node_->get_logger(), "Arduino: %s", l.c_str());
        if (l.rfind("ERR", 0) == 0 && l != last_err_) {last_err_ = l; link_ok_ = -1;}  // show it in the GUI
      }
    }
    // Opening the port resets the Mega. Its bootloader runs for about 1 s and, if it receives any byte, stays in
    // programming mode and never starts the sketch: send nothing until READY (or 3 s, for boards that do not reset).
    const bool booting = !arduino_ok_ &&
      std::chrono::steady_clock::now() - opened_at_ < std::chrono::seconds(3);
    if (booting) {return;}
    if (ticks_ % 20 == 1) {serial_send("P\n");}
    if (!arduino_ok_ || fd_ < 0) {return;}
    for (size_t i = 0; i < joints_.size(); ++i) {
      const auto & j = joints_[i];
      const double us = j.min_us + std::clamp(raw_[i], 0.0, j.range) / j.range * (j.max_us - j.min_us);
      if (std::fabs(us - sent_us_[i]) < 0.5) {continue;}
      char cmd[32];
      std::snprintf(cmd, sizeof(cmd), "S %d %.1f\n", j.channel, us);
      serial_send(cmd);
      sent_us_[i] = us;
    }
  }

  void update_link()
  {
    if (!pub_) {
      const bool alive = arduino_ok_ &&
        std::chrono::steady_clock::now() - last_reply_ < std::chrono::milliseconds(2500);
      const int st = fd_ < 0 ? 0 : !alive ? 1 : !pca_ok_ ? 2 : 3;
      if (st == link_ok_) {return;}
      link_ok_ = st;
      const QString port = QString::fromStdString(port_);
      const char * txt[] = {
        "● NO SE PUEDE ABRIR %1: ¿Arduino enchufada? ¿Puerto correcto (ls /dev/ttyUSB* /dev/ttyACM*)? ¿Está abierto "
        "el monitor serie del Arduino IDE? (ciérralo)",
        "● Arduino en %1 sin respuesta (al abrir el puerto se reinicia: espera ≈ 3 s). Si sigue así: ¿tiene flasheado "
        "calleja_pca9685_slave? (en el Serial Monitor, a 115200, debe salir READY)",
        "● Arduino en %1 conectada, pero la PCA9685 NO responde por I2C: revisa 5V→VCC, GND→GND, pin 20→SDA, "
        "pin 21→SCL",
        "● Arduino en %1 y PCA9685 conectadas"};
      QString msg = QString::fromUtf8(txt[st]).arg(port);
      if (st != 3 && !last_err_.empty()) {msg += "\nÚltimo mensaje de la Arduino: " + QString::fromStdString(last_err_);}
      link_->setText(msg);
      link_->setStyleSheet(st == 3 ? "color: #1e8a5a; font-weight: bold;" : "color: #b00020; font-weight: bold;");
      return;
    }
    const int ok = pub_->get_subscription_count() > 0;
    if (ok == link_ok_) {return;}  // repaint only on change (the window may be drawn over ssh -X)
    link_ok_ = ok;
    link_->setText(ok ? "● Conectado al robot (legs_position_controller)" :
      "● SIN CONEXIÓN con el robot: nadie escucha los comandos. ¿Está lanzado el robot? Si la GUI corre en otro "
      "ordenador: misma red y mismo ROS_DOMAIN_ID (ver el README).");
    link_->setStyleSheet(ok ? "color: #1e8a5a; font-weight: bold;" : "color: #b00020; font-weight: bold;");
  }

  // Raw servo angle for joint angle q of joint i with its calibration (or none yet).
  double raw_for(size_t i, double q, bool use_offset = true) const
  {
    const auto & j = joints_[i];
    const double a = q + (use_offset ? j.offset : 0.0);
    return j.inverted ? M_PI - a : a;
  }

  // Joints already calibrated stay at their 90 deg; the others at raw 90 deg.
  void hold_others()
  {
    for (size_t i = 0; i < joints_.size(); ++i) {
      if (i == cur_) {continue;}
      raw_[i] = joints_[i].done ? raw_for(i, M_PI / 2) : M_PI / 2;
    }
  }

  void move_towards(double & v, double target, double step)
  {
    v += std::clamp(target - v, -step, step);
  }

  void motion(double dt)
  {
    hold_others();
    const auto & j = joints_[cur_];
    phase_t_ += dt;
    switch (step_) {
      case Step::DIRECTION: {
          // slow 90 -> 90 + dir_test (raw), wait, fast back to 90, wait, repeat
          const double up = M_PI / 2 + j.dir_test;
          if (phase_ == 0) {
            move_towards(raw_[cur_], up, speed_ * dt);
            if (std::abs(raw_[cur_] - up) < 1e-6) {phase_ = 1; phase_t_ = 0;}
          } else if (phase_ == 1 && phase_t_ > 0.6) {
            raw_[cur_] = M_PI / 2; phase_ = 2; phase_t_ = 0;
          } else if (phase_ == 2 && phase_t_ > 1.0) {
            phase_ = 0;
          }
          break;
        }
      case Step::FINE:
        raw_[cur_] = raw_for(cur_, M_PI / 2 + fine_, false);
        break;
      case Step::TRAVEL: {
          // joint space with the calibration: 90 -> lower -> upper -> 90, slowly
          const double goals[] = {j.lower, j.upper, M_PI / 2};
          move_towards(q_travel_, goals[phase_], speed_ * dt);
          if (std::abs(q_travel_ - goals[phase_]) < 1e-6) {phase_ = (phase_ + 1) % 3;}
          raw_[cur_] = raw_for(cur_, q_travel_);
          break;
        }
      default:
        raw_[cur_] = joints_[cur_].done ? raw_for(cur_, M_PI / 2) : M_PI / 2;
        break;
    }
    for (auto & r : raw_) {r = std::clamp(r, 0.0, M_PI);}
  }

  QPushButton * button(const QString & text, std::function<void()> f, const char * color = nullptr)
  {
    auto * b = new QPushButton(text);
    b->setMinimumHeight(48);
    QFont fnt = b->font(); fnt.setPointSize(13); b->setFont(fnt);
    if (color) {b->setStyleSheet(QString("background-color: %1; color: white; font-weight: bold;").arg(color));}
    QObject::connect(b, &QPushButton::clicked, f);
    buttons_->addWidget(b);
    return b;
  }

  void build_ui()
  {
    win_.setWindowTitle("Calleja: calibración de servos");
    auto * v = new QVBoxLayout(&win_);
    title_ = new QLabel; QFont f = title_->font(); f.setPointSize(17); f.setBold(true); title_->setFont(f);
    text_ = new QLabel; text_->setWordWrap(true); QFont f2 = text_->font(); f2.setPointSize(13); text_->setFont(f2);
    // The image takes the free space and never pushes the buttons out of a small screen (VNC)
    image_ = new QLabel; image_->setAlignment(Qt::AlignCenter); image_->setMinimumSize(320, 160);
    image_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    status_ = new QLabel; status_->setStyleSheet("color: #555;");
    link_ = new QLabel; link_->setWordWrap(true);
    v->addWidget(link_);
    v->addWidget(title_);
    v->addWidget(text_);
    v->addWidget(image_, 1);
    v->addWidget(status_);
    buttons_ = new QHBoxLayout;
    v->addLayout(buttons_);
    auto * stop = new QPushButton("PARAR (mantener posición)");
    stop->setMinimumHeight(48);
    stop->setStyleSheet("background-color: #b00020; color: white; font-weight: bold;");
    QObject::connect(stop, &QPushButton::clicked, [this, stop]() {
        paused_ = !paused_;
        stop->setText(paused_ ? "CONTINUAR" : "PARAR (mantener posición)");
      });
    v->addWidget(stop);
  }

  void clear_buttons()
  {
    while (auto * it = buttons_->takeAt(0)) {
      if (it->widget()) {it->widget()->deleteLater();}
      delete it;
    }
  }

  void set_image(const std::string & file)
  {
    image_file_ = file;
    shown_size_ = image_->size();
    QPixmap px(QString::fromStdString(images_ + "/" + file));
    image_->setPixmap(px.scaled(image_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
  }

public:
  // Rescale the image when the window size changes
  void refresh_image()
  {
    if (image_file_.empty() || image_->size() == shown_size_) {return;}
    set_image(image_file_);
  }

private:

  QString header() const
  {
    const auto & j = joints_[cur_];
    return QString("Servo %1/6 · canal %2 (PCA9685 %3) · %4 (%5)").arg(cur_ + 1).arg(j.channel)
           .arg(QString::fromStdString(j.board)).arg(kNames[cur_]).arg(kHuman[cur_]);
  }

  void show_step(Step s)
  {
    step_ = s; phase_ = 0; phase_t_ = 0; paused_ = false;
    clear_buttons();
    status_->setText(QString("Archivo de calibración: %1").arg(QString::fromStdString(config_)));
    auto & j = joints_[std::min(cur_, joints_.size() - 1)];
    switch (s) {
      case Step::WELCOME:
        title_->setText("Calibración de los servos de las piernas");
        text_->setText("Pon el robot sobre un soporte con las piernas en el aire: los servos se van a mover solos.\n"
          "Todos los servos están ahora a 90°. Vamos servo a servo: montar el horn a 90°, comprobar el sentido de "
          "giro, ajustar el offset y comprobar el recorrido. Al final se guardan los offsets y los sentidos.");
        image_->clear(); image_file_.clear();
        button("Empezar", [this]() {show_step(Step::MOUNT);}, "#1e6b2a");
        break;
      case Step::MOUNT:
        title_->setText(header());
        text_->setText("1/4 Montaje. El servo está a 90°. Monta el horn para que la pieza naranja quede como en la "
          "imagen. Si no cae justo por los dientes del eje, déjalo lo más cerca posible: se corrige en el ajuste "
          "fino.");
        set_image(j.name + "_mount.png");
        button("Montado →", [this]() {show_step(Step::DIRECTION);}, "#1e6b2a");
        button("Saltar este servo", [this]() {next_joint();});
        break;
      case Step::DIRECTION:
        title_->setText(header());
        text_->setText(QString("2/4 Sentido de giro. El servo gira despacio de 90° a %1° y vuelve rápido a 90°, en "
          "bucle. ¿Gira en el sentido de la flecha azul de la imagen?").arg(deg(M_PI / 2 + j.dir_test), 0, 'f', 0));
        set_image(j.name + "_dir.png");
        button("Sí, como la flecha", [this]() {joints_[cur_].inverted = false; fine_ = 0; show_step(Step::FINE);},
          "#1e6b2a");
        button("No, gira al revés", [this]() {joints_[cur_].inverted = true; fine_ = 0; show_step(Step::FINE);},
          "#a05a00");
        button("← Volver al montaje", [this]() {show_step(Step::MOUNT);});
        break;
      case Step::FINE: {
          title_->setText(header());
          set_image(j.name + "_mount.png");
          auto update = [this]() {
              QString t = QString("3/4 Ajuste fino. Corrige hasta que la pieza naranja quede exactamente a 90°, como "
                "en la imagen.\nCorrección actual: %1°").arg(deg(fine_), 0, 'f', 1);
              if (std::abs(fine_) > rad(10.0)) {
                t += "  (más de 10°: mejor recolocar el horn un diente y volver a ajustar)";
              }
              text_->setText(t);
            };
          update();
          for (double d : {-2.0, -0.5, 0.5, 2.0}) {
            button(QString("%1%2°").arg(d > 0 ? "+" : "").arg(d), [this, d, update]() {
                fine_ = std::clamp(fine_ + rad(d), rad(-30.0), rad(30.0)); update();
              });
          }
          button("Coincide →", [this]() {
              joints_[cur_].offset = fine_; q_travel_ = M_PI / 2; show_step(Step::TRAVEL);
            }, "#1e6b2a");
          break;
        }
      case Step::TRAVEL:
        title_->setText(header());
        text_->setText(QString("4/4 Recorrido, ya con la calibración. El joint va despacio a %1° (mínimo), a %2° "
          "(máximo) y vuelve a 90°. ¿Llega a las dos posiciones de la imagen sin chocar? Si va a chocar, pulsa "
          "PARAR.").arg(deg(j.lower), 0, 'f', 0).arg(deg(j.upper), 0, 'f', 0));
        set_image(j.name + "_range.png");
        button("Correcto, siguiente servo", [this]() {joints_[cur_].done = true; next_joint();}, "#1e6b2a");
        button("Repetir este servo", [this]() {
            joints_[cur_].offset = 0; joints_[cur_].inverted = false; show_step(Step::MOUNT);
          }, "#a05a00");
        break;
      case Step::SUMMARY: {
          title_->setText("Resumen de la calibración");
          QString t = "<table cellpadding=4><tr><th align=left>joint</th><th>canal</th><th>sentido</th>"
            "<th>offset</th></tr>";
          for (const auto & jj : joints_) {
            t += QString("<tr><td>%1</td><td align=center>%2</td><td align=center>%3</td><td align=right>%4</td>"
              "</tr>").arg(QString::fromStdString(jj.name)).arg(jj.channel)
              .arg(jj.done ? (jj.inverted ? "invertido" : "normal") : "sin calibrar")
              .arg(jj.done ? QString("%1°").arg(deg(jj.offset), 0, 'f', 1) : QString("-"));
          }
          text_->setText(t + "</table>");
          image_->clear(); image_file_.clear();
          button("Guardar en el YAML", [this]() {save();}, "#1e6b2a");
          button("Repetir desde el primer servo", [this]() {cur_ = 0; show_step(Step::MOUNT);});
          break;
        }
    }
  }

  void next_joint()
  {
    if (++cur_ >= joints_.size()) {
      cur_ = joints_.size() - 1;
      show_step(Step::SUMMARY);
    } else {
      show_step(Step::MOUNT);
    }
  }

  // Rewrites the YAML: same header comments and wiring, new offset_rad / inverted for the calibrated joints.
  void save()
  {
    const fs::path path = fs::canonical(config_);  // with --symlink-install, the file in the source tree
    std::ifstream in(path);
    std::stringstream header;
    std::string line;
    while (std::getline(in, line) && (line.empty() || line[0] == '#')) {header << line << "\n";}
    in.close();
    YAML::Node cfg = YAML::LoadFile(path.string());
    fs::copy_file(path, path.string() + ".bak", fs::copy_options::overwrite_existing);
    char date[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M", std::localtime(&now));
    bool all = true;
    std::ofstream out(path);
    out << header.str();
    out << "i2c_device: " << cfg["i2c_device"].as<std::string>() << "\n";
    out << "pwm_frequency_hz: " << cfg["pwm_frequency_hz"].as<std::string>() << "\n";
    for (const auto & j : joints_) {all = all && j.done;}
    out << "calibrated: " << (all ? "true" : "false") << "\n";
    out << "calibration_date: '" << date << "'\n";
    out << "servos:\n";
    for (const auto & j : joints_) {
      const auto s = cfg["servos"][j.name];
      const double off = j.done ? j.offset : s["offset_rad"].as<double>();
      const bool inv = j.done ? j.inverted : s["inverted"].as<bool>();
      char buf[300];
      std::snprintf(buf, sizeof(buf), "  %s: {channel: %d, board_address: '%s', min_pulse_us: %s, max_pulse_us: %s, "
        "range_rad: %s, offset_rad: %.4f, inverted: %s}\n", j.name.c_str(), j.channel, j.board.c_str(),
        s["min_pulse_us"].as<std::string>().c_str(), s["max_pulse_us"].as<std::string>().c_str(),
        s["range_rad"].as<std::string>().c_str(), off, inv ? "true" : "false");
      out << buf;
    }
    out.close();
    RCLCPP_INFO(node_->get_logger(), "Calibration saved in %s (previous file: %s.bak)", path.c_str(), path.c_str());
    QMessageBox::information(&win_, "Guardado", QString("Calibración guardada en\n%1\n\n(copia anterior: .bak)\n\n"
      "Este archivo está en el ordenador donde corre la GUI. Si no es la Raspberry, súbelo al repo (git commit + "
      "push) y haz git pull en la Raspberry, o cópialo con scp.\n\n"
      "Relanza el robot (robot.launch.py) para usarla.").arg(QString::fromStdString(path.string())));
  }

  rclcpp::Node::SharedPtr node_;
  rclcpp::Publisher<std_msgs::msg::Float64MultiArray>::SharedPtr pub_;
  std::string config_, images_, image_file_;
  QSize shown_size_;
  double speed_;
  std::vector<Joint> joints_;
  std::vector<double> raw_;
  size_t cur_{0};
  Step step_{Step::WELCOME};
  int phase_{0};
  double phase_t_{0}, fine_{0}, q_travel_{M_PI / 2};
  bool paused_{false};

  QWidget win_;
  QLabel * title_, * text_, * image_, * status_, * link_;
  unsigned ticks_{0};
  std::string port_, rx_, last_err_;
  int fd_{-1};
  bool arduino_ok_{false}, pca_ok_{false};
  std::chrono::steady_clock::time_point last_reply_, opened_at_;
  std::vector<double> sent_us_;
  int link_ok_{-1};
  QHBoxLayout * buttons_;
};

int main(int argc, char ** argv)
{
  // The Raspberry runs Ubuntu Server (headless): without a display Qt would abort with a cryptic message.
  if (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY") && !std::getenv("QT_QPA_PLATFORM")) {
    std::fprintf(stderr,
      "\n[servo_calibration] No hay pantalla (DISPLAY vacío). En la Raspberry sin escritorio:\n"
      "  a) Conéctate desde el portátil con  ssh -X <usuario>@<ip-de-la-pi>  y lanza ahí el mismo launch, o\n"
      "  b) en la Pi:     ros2 launch stair_climber_bringup servo_calibration.launch.py gui:=false\n"
      "     en el portátil: ros2 launch stair_climber_bringup servo_calibration.launch.py robot:=false\n"
      "     (misma red y mismo ROS_DOMAIN_ID).\n\n");
    return 1;
  }
  rclcpp::init(argc, argv);
  QApplication app(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("servo_calibration");
  Calibration cal(node);
  cal.window().resize(1000, 700);
  cal.window().show();
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&cal]() {cal.tick(); cal.refresh_image();});
  timer.start(50);
  const int r = app.exec();
  rclcpp::shutdown();
  return r;
}
