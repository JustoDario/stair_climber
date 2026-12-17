// climb_tuner_gui: desktop GUI of stair_climber_locomotion/climb_tuner (the tuner runs on the robot, this on the laptop).
//
//   - Phase list of the climb; the parameters of the selected phase (sent to the robot as ROS parameters) and its
//     keyframes, which can be edited by hand (advanced: symmetric by default).
//   - Preview: the digital twin (/twin/joint_states, URDF in RViz) plays the selected phase with the leg IK, and the
//     GUI shows the smallest margin of every joint to its URDF limit along the phase.
//   - Buttons: go to the start of the phase, run it, run from it to the end (optionally pausing after each phase),
//     continue, STOP (space bar / Esc), global speed factor, save (robot + copy in this computer's repository).
//   - Attempt notes (OK / fail + text) appended by the robot to its attempt log with the phase parameters.
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDoubleSpinBox>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegExp>
#include <QSlider>
#include <QSplitter>
#include <QTableWidget>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "lsrc_mov_control/leg_ik.hpp"
#include "lsrc_mov_control/robot_config.hpp"
#include "pluginlib/class_loader.hpp"
#include "rcl_interfaces/msg/log.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "std_msgs/msg/string.hpp"
#include "std_srvs/srv/trigger.hpp"
#include "urdf/model.h"

#include "stair_climber_locomotion/climb_recipe.hpp"

using stair_climber_locomotion::ClimbRecipe;
using stair_climber_locomotion::EmotePoint;
using stair_climber_locomotion::Keyframe;
using stair_climber_locomotion::ParamSpec;

namespace
{

std::vector<double> to_vector(const rclcpp::Parameter & p)
{
  switch (p.get_type()) {
    case rclcpp::ParameterType::PARAMETER_DOUBLE: return {p.as_double()};
    case rclcpp::ParameterType::PARAMETER_INTEGER: return {static_cast<double>(p.as_int())};
    case rclcpp::ParameterType::PARAMETER_DOUBLE_ARRAY: return p.as_double_array();
    case rclcpp::ParameterType::PARAMETER_INTEGER_ARRAY: {
        std::vector<double> v;
        for (auto i : p.as_integer_array()) {v.push_back(static_cast<double>(i));}
        return v;
      }
    default: return {};
  }
}

QString fmt(double v, int decimals = 2)
{
  QString s = QString::number(v, 'f', decimals);
  if (s.contains('.')) {
    while (s.endsWith('0')) {s.chop(1);}
    if (s.endsWith('.')) {s.chop(1);}
  }
  return s;
}

QString fmt_list(const std::vector<double> & v)
{
  QStringList parts;
  for (double x : v) {parts << fmt(x, 3);}
  return parts.join(", ");
}

bool parse_list(const QString & text, std::vector<double> & out)
{
  out.clear();
  for (const auto & part : text.split(QRegExp("[,;\\s]+"), Qt::SkipEmptyParts)) {
    bool ok = false;
    const double v = part.toDouble(&ok);
    if (!ok) {return false;}
    out.push_back(v);
  }
  return !out.empty();
}

}  // namespace

class ClimbTunerWindow : public QWidget
{
public:
  explicit ClimbTunerWindow(rclcpp::Node::SharedPtr node)
  : node_(node), ik_loader_("lsrc_mov_control", "lsrc_mov_control::LegIK")
  {
    const auto robot = node_->declare_parameter<std::string>("robot_name", "stair_climber");
    tuner_ = "/" + robot + "/climb_tuner";
    local_recipe_ = node_->declare_parameter<std::string>("local_recipe_file", "");
    local_emotes_ = node_->declare_parameter<std::string>("local_emotes_file", "");
    emote_name_ = node_->declare_parameter<std::string>("emote_name", "climb_178_real");

    // Leg IK and URDF limits of this computer, for the preview and the margins (the robot checks again).
    robot_cfg_ = lsrc_mov_control::load_robot_config(*node_);
    ik_ = ik_loader_.createSharedInstance(node_->declare_parameter<std::string>("ik_plugin", ""));
    ik_->initialize(*node_, robot_cfg_);
    joints_ = robot_cfg_.all_joints();
    urdf::Model model;
    if (model.initString(node_->declare_parameter<std::string>("robot_description", ""))) {
      for (const auto & j : joints_) {
        const auto joint = model.getJoint(j);
        if (joint && joint->limits) {limits_.push_back({joint->limits->lower, joint->limits->upper});}
      }
    }
    if (limits_.size() != joints_.size()) {limits_.clear();}

    params_ = std::make_shared<rclcpp::AsyncParametersClient>(node_, tuner_);
    save_client_ = node_->create_client<std_srvs::srv::Trigger>(tuner_ + "/guardar");
    command_pub_ = node_->create_publisher<std_msgs::msg::String>(tuner_ + "/command", 10);
    note_pub_ = node_->create_publisher<std_msgs::msg::String>(tuner_ + "/nota", 10);
    twin_pub_ = node_->create_publisher<sensor_msgs::msg::JointState>("/twin/joint_states", 10);
    state_sub_ = node_->create_subscription<std_msgs::msg::String>(
      tuner_ + "/state", 10, [this](std_msgs::msg::String::ConstSharedPtr m) {on_state(m->data);});
    rosout_sub_ = node_->create_subscription<rcl_interfaces::msg::Log>(
      "/rosout", rclcpp::QoS(100), [this](rcl_interfaces::msg::Log::ConstSharedPtr m) {on_log(*m);});

    build_ui();
    setWindowTitle(QString("Calibrador de la subida - %1").arg(QString::fromStdString(tuner_)));
    select_phase(0);

    auto * ros_timer = new QTimer(this);
    connect(ros_timer, &QTimer::timeout, this, [this]() {tick();});
    ros_timer->start(20);
    auto * twin_timer = new QTimer(this);
    connect(twin_timer, &QTimer::timeout, this, [this]() {preview_tick();});
    twin_timer->start(100);
  }

protected:
  void keyPressEvent(QKeyEvent * e) override
  {
    if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Escape) {command("parar"); return;}
    if (e->key() == Qt::Key_S && (e->modifiers() & Qt::ControlModifier)) {save(); return;}
    QWidget::keyPressEvent(e);
  }

  void closeEvent(QCloseEvent * e) override
  {
    command("parar");
    if (unsaved_) {
      const auto a = QMessageBox::question(this, "Cambios sin guardar",
          "Hay parámetros cambiados sin guardar en el robot. ¿Salir igualmente?\n"
          "(Siguen en el robot mientras no se apague climb_tuner.)", QMessageBox::Yes | QMessageBox::Cancel);
      if (a == QMessageBox::Cancel) {e->ignore(); return;}
    }
    for (int i = 0; i < 3; ++i) {rclcpp::spin_some(node_);}
    e->accept();
  }

private:
  struct Limit
  {
    double lower, upper;
  };

  // ---------------- UI ----------------

  QPushButton * button(const QString & text, const char * color = nullptr)
  {
    auto * b = new QPushButton(text);
    b->setFocusPolicy(Qt::NoFocus);  // the space bar is STOP, never "click the focused button"
    if (color) {b->setStyleSheet(QString("background-color: %1; color: white; font-weight: bold;").arg(color));}
    return b;
  }

  void build_ui()
  {
    auto * root = new QVBoxLayout(this);
    link_ = new QLabel("Buscando climb_tuner en el robot...");
    link_->setStyleSheet("color: #b00020; font-weight: bold;");
    root->addWidget(link_);

    auto * split = new QSplitter;
    root->addWidget(split, 1);

    // Left: phases
    auto * left = new QWidget;
    auto * ll = new QVBoxLayout(left);
    ll->addWidget(new QLabel("<b>Fases</b> (● = los pies están en su inicio)"));
    phase_list_ = new QListWidget;
    phase_list_->setFocusPolicy(Qt::NoFocus);
    for (size_t k = 0; k < ClimbRecipe::phases().size(); ++k) {phase_list_->addItem("");}
    connect(phase_list_, &QListWidget::currentRowChanged, this, [this](int r) {if (r >= 0) {select_phase(r);}});
    ll->addWidget(phase_list_);
    auto * nav = new QHBoxLayout;
    auto * prev = button("◀ Anterior");
    auto * next = button("Siguiente ▶");
    connect(prev, &QPushButton::clicked, this, [this]() {select_phase(std::max(0, phase_ - 1));});
    connect(next, &QPushButton::clicked, this, [this]() {
        select_phase(std::min<int>(ClimbRecipe::phases().size() - 1, phase_ + 1));
      });
    nav->addWidget(prev);
    nav->addWidget(next);
    ll->addLayout(nav);
    total_ = new QLabel;
    ll->addWidget(total_);
    split->addWidget(left);

    // Center: parameters, margins, keyframes, preview
    auto * center = new QWidget;
    auto * cl = new QVBoxLayout(center);
    phase_title_ = new QLabel;
    QFont f = phase_title_->font();
    f.setPointSize(f.pointSize() + 3);
    f.setBold(true);
    phase_title_->setFont(f);
    cl->addWidget(phase_title_);
    phase_help_ = new QLabel;
    phase_help_->setWordWrap(true);
    cl->addWidget(phase_help_);
    auto * pbox = new QGroupBox("Parámetros (Intro para aplicar; las listas, separadas por comas)");
    param_grid_ = new QGridLayout(pbox);
    cl->addWidget(pbox);
    auto * defaults = button("Valores por defecto de esta fase (= climb_178)");
    connect(defaults, &QPushButton::clicked, this, [this]() {reset_phase();});
    cl->addWidget(defaults);
    margins_ = new QLabel;
    margins_->setWordWrap(true);
    cl->addWidget(margins_);

    auto * kbox = new QGroupBox("Avanzado: keyframes de la fase (mm respecto al eje de la coxa; t en s desde el inicio)");
    auto * kl = new QVBoxLayout(kbox);
    symmetric_ = new QCheckBox("Simétrico (editar una pierna copia a la otra)");
    symmetric_->setChecked(true);
    symmetric_->setFocusPolicy(Qt::NoFocus);
    kl->addWidget(symmetric_);
    table_ = new QTableWidget(0, 7);
    table_->setHorizontalHeaderLabels({"t", "x izq", "apertura izq", "z izq", "x der", "apertura der", "z der"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    connect(table_, &QTableWidget::cellChanged, this, [this](int r, int c) {on_cell(r, c);});
    kl->addWidget(table_);
    auto * clear = button("Quitar las ediciones de esta fase");
    connect(clear, &QPushButton::clicked, this, [this]() {send_overrides(phase_, {});});
    kl->addWidget(clear);
    cl->addWidget(kbox, 1);

    auto * prev_box = new QGroupBox("Vista previa en el gemelo de RViz");
    auto * pl = new QHBoxLayout(prev_box);
    play_ = button("▶ Reproducir");
    connect(play_, &QPushButton::clicked, this, [this]() {
        playing_preview_ = !playing_preview_;
        if (playing_preview_ && slider_->value() >= slider_->maximum()) {slider_->setValue(0);}
        play_->setText(playing_preview_ ? "❚❚ Pausa" : "▶ Reproducir");
      });
    slider_ = new QSlider(Qt::Horizontal);
    slider_->setFocusPolicy(Qt::NoFocus);
    connect(slider_, &QSlider::valueChanged, this, [this](int) {publish_twin();});
    preview_t_ = new QLabel;
    pl->addWidget(play_);
    pl->addWidget(slider_, 1);
    pl->addWidget(preview_t_);
    cl->addWidget(prev_box);
    split->addWidget(center);

    // Right: execution, notes, log
    auto * right = new QWidget;
    auto * rl = new QVBoxLayout(right);
    auto * stop = button("PARAR (espacio / Esc)", "#b00020");
    stop->setMinimumHeight(54);
    connect(stop, &QPushButton::clicked, this, [this]() {command("parar");});
    rl->addWidget(stop);
    auto * go = button("Ir al inicio de la fase (despacio)");
    connect(go, &QPushButton::clicked, this, [this]() {command("ir_inicio " + std::to_string(phase_));});
    auto * run = button("Ejecutar la fase", "#1e5a8a");
    run->setMinimumHeight(40);
    connect(run, &QPushButton::clicked, this, [this]() {command("ejecutar " + std::to_string(phase_));});
    auto * run_all = button("Ejecutar desde esta fase hasta el final");
    pause_ = new QCheckBox("Pausar entre fases");
    pause_->setFocusPolicy(Qt::NoFocus);
    connect(run_all, &QPushButton::clicked, this, [this]() {
        command("ejecutar_desde " + std::to_string(phase_) + (pause_->isChecked() ? " pausa" : ""));
      });
    auto * from_start = button("Subida entera (desde la fase 1)");
    connect(from_start, &QPushButton::clicked, this, [this]() {
        command(std::string("ejecutar_desde 0") + (pause_->isChecked() ? " pausa" : ""));
      });
    auto * cont = button("Continuar (tras una pausa)");
    connect(cont, &QPushButton::clicked, this, [this]() {command("continuar");});
    for (auto * w : {go, run, run_all}) {rl->addWidget(w);}
    rl->addWidget(pause_);
    rl->addWidget(from_start);
    rl->addWidget(cont);

    auto * speed_row = new QHBoxLayout;
    speed_row->addWidget(new QLabel("Velocidad global (x):"));
    speed_ = new QDoubleSpinBox;
    speed_->setRange(0.2, 1.0);
    speed_->setSingleStep(0.1);
    speed_->setValue(1.0);
    speed_->setFocusPolicy(Qt::ClickFocus);
    connect(speed_, &QDoubleSpinBox::editingFinished, this, [this]() {
        set_remote({rclcpp::Parameter("velocidad", speed_->value())}, [](bool) {});
      });
    speed_row->addWidget(speed_);
    rl->addLayout(speed_row);

    state_ = new QLabel("-");
    state_->setWordWrap(true);
    rl->addWidget(state_);
    progress_ = new QProgressBar;
    rl->addWidget(progress_);
    message_ = new QLabel;
    message_->setWordWrap(true);
    message_->setStyleSheet("color: #b05000; font-weight: bold;");
    rl->addWidget(message_);

    auto * note_box = new QGroupBox("Anotar el intento (con los parámetros de la última fase hecha)");
    auto * nl = new QVBoxLayout(note_box);
    note_ = new QLineEdit;
    note_->setPlaceholderText("Qué ha pasado: p. ej. la tibia toca la contrahuella");
    nl->addWidget(note_);
    auto * nb = new QHBoxLayout;
    auto * ok = button("Salió bien", "#1e8a5a");
    auto * bad = button("Falló", "#b05000");
    connect(ok, &QPushButton::clicked, this, [this]() {note("OK");});
    connect(bad, &QPushButton::clicked, this, [this]() {note("FALLO");});
    nb->addWidget(ok);
    nb->addWidget(bad);
    nl->addLayout(nb);
    rl->addWidget(note_box);

    auto * save_b = button("Guardar receta + emote (Ctrl+S)", "#1e8a5a");
    connect(save_b, &QPushButton::clicked, this, [this]() {save();});
    rl->addWidget(save_b);
    log_ = new QPlainTextEdit;
    log_->setReadOnly(true);
    log_->setFocusPolicy(Qt::NoFocus);
    log_->setMaximumBlockCount(400);
    rl->addWidget(log_, 1);
    split->addWidget(right);
    split->setStretchFactor(1, 2);
    resize(1500, 900);
  }

  // ---------------- Phase panel ----------------

  void select_phase(int k)
  {
    phase_ = k;
    if (phase_list_->currentRow() != k) {phase_list_->setCurrentRow(k);}
    const auto & ph = ClimbRecipe::phases()[k];
    phase_title_->setText(QString("%1").arg(QString::fromStdString(ph.title)));
    phase_help_->setText(QString::fromStdString(ph.help));
    while (auto * item = param_grid_->takeAt(0)) {
      delete item->widget();
      delete item;
    }
    fields_.clear();
    int row = 0;
    for (const char * h : {"Parámetro", "Valor", "Unidad", "Rango", "Por defecto"}) {
      param_grid_->addWidget(new QLabel(QString("<b>%1</b>").arg(h)), 0, row++);
    }
    row = 1;
    for (const auto & s : ph.params) {
      auto * name = new QLabel(QString::fromStdString(s.name));
      name->setToolTip(QString::fromStdString(s.help));
      auto * edit = new QLineEdit;
      edit->setToolTip(QString::fromStdString(s.help));
      const std::string full = ph.name + "." + s.name;
      connect(edit, &QLineEdit::returnPressed, this, [this, edit, full, s]() {apply_field(edit, full, s);});
      param_grid_->addWidget(name, row, 0);
      param_grid_->addWidget(edit, row, 1);
      param_grid_->addWidget(new QLabel(QString::fromStdString(s.unit)), row, 2);
      param_grid_->addWidget(new QLabel(QString("[%1, %2]").arg(fmt(s.min)).arg(fmt(s.max))), row, 3);
      param_grid_->addWidget(new QLabel(fmt_list(s.def)), row, 4);
      fields_.push_back({edit, full});
      ++row;
    }
    refresh();
  }

  // Everything that depends on the recipe: fields, keyframe table, preview, margins, phase list.
  void refresh()
  {
    for (auto & [edit, full] : fields_) {
      if (!edit->hasFocus() || edit->text().isEmpty()) {edit->setText(fmt_list(recipe_.get(full)));}
    }
    const auto kf = recipe_.phase_keyframes(phase_);
    filling_table_ = true;
    table_->setRowCount(static_cast<int>(kf.size()));
    for (size_t i = 0; i < kf.size(); ++i) {
      const double v[7] = {kf[i].t, kf[i].left.x, kf[i].left.dy, kf[i].left.z, kf[i].right.x, kf[i].right.dy,
        kf[i].right.z};
      const bool edited = recipe_.overrides().count({static_cast<size_t>(phase_), i}) > 0;
      for (int c = 0; c < 7; ++c) {
        auto * item = new QTableWidgetItem(fmt(v[c], 2));
        if (i == 0) {
          item->setFlags(item->flags() & ~Qt::ItemIsEditable);  // the start = end of the previous phase
          item->setBackground(QColor("#eeeeee"));
        } else if (edited) {
          item->setBackground(QColor("#fff2b3"));
        }
        table_->setItem(static_cast<int>(i), c, item);
      }
    }
    filling_table_ = false;
    build_preview();
    double total = 0.0;
    for (size_t k = 0; k < ClimbRecipe::phases().size(); ++k) {
      total += recipe_.phase_keyframes(k).back().t;
    }
    total_->setText(QString("Subida entera: %1 s (a velocidad 1)").arg(fmt(total, 1)));
    update_phase_list();
  }

  void update_phase_list()
  {
    for (size_t k = 0; k < ClimbRecipe::phases().size(); ++k) {
      QString mark = "   ";
      if (static_cast<int>(k) == running_phase_) {mark = "▶ ";} else if (static_cast<int>(k) == at_start_) {mark = "● ";}
      phase_list_->item(static_cast<int>(k))->setText(QString("%1%2  (%3 s)").arg(mark)
          .arg(QString::fromStdString(ClimbRecipe::phases()[k].title))
          .arg(fmt(recipe_.phase_keyframes(k).back().t, 1)));
    }
  }

  void apply_field(QLineEdit * edit, const std::string & full, const ParamSpec & s)
  {
    std::vector<double> v;
    if (!parse_list(edit->text(), v)) {
      log("Valor no válido en " + full);
      return;
    }
    ClimbRecipe test = recipe_;
    const auto err = test.set(full, v);
    if (!err.empty()) {
      log("No aceptado: " + err);
      return;
    }
    const auto p = s.is_list() ? rclcpp::Parameter("fase." + full, v) : rclcpp::Parameter("fase." + full, v.front());
    set_remote({p}, [this, full, v](bool ok) {
        if (ok) {
          recipe_.set(full, v);
          unsaved_ = true;
          refresh();
        }
      });
  }

  void reset_phase()
  {
    const auto & ph = ClimbRecipe::phases()[phase_];
    std::vector<rclcpp::Parameter> ps;
    for (const auto & s : ph.params) {
      ps.push_back(s.is_list() ? rclcpp::Parameter("fase." + ph.name + "." + s.name, s.def) :
        rclcpp::Parameter("fase." + ph.name + "." + s.name, s.def.front()));
    }
    set_remote(ps, [this, ph](bool ok) {
        if (!ok) {return;}
        for (const auto & s : ph.params) {recipe_.set(ph.name + "." + s.name, s.def);}
        unsaved_ = true;
        refresh();
      });
  }

  // A keyframe cell edited by hand: becomes (or updates) an override of that keyframe.
  void on_cell(int r, int c)
  {
    if (filling_table_ || r <= 0) {return;}
    bool ok = false;
    const double v = table_->item(r, c)->text().toDouble(&ok);
    if (!ok) {log("Número no válido"); refresh(); return;}
    if (symmetric_->isChecked() && c >= 1) {
      const int other = c <= 3 ? c + 3 : c - 3;
      filling_table_ = true;
      table_->item(r, other)->setText(fmt(v, 2));
      filling_table_ = false;
    }
    double row[7];
    for (int i = 0; i < 7; ++i) {row[i] = table_->item(r, i)->text().toDouble();}
    const double t_prev = table_->item(r - 1, 0)->text().toDouble();
    const double t_next = r + 1 < table_->rowCount() ? table_->item(r + 1, 0)->text().toDouble() : 1e9;
    if (row[0] <= t_prev || row[0] >= t_next) {
      log("El tiempo del keyframe tiene que quedar entre el anterior y el siguiente");
      refresh();
      return;
    }
    auto overrides = phase_overrides(phase_);
    overrides[static_cast<size_t>(r)] = Keyframe{row[0], {row[1], row[2], row[3]}, {row[4], row[5], row[6]}};
    send_overrides(phase_, overrides);
  }

  std::map<size_t, Keyframe> phase_overrides(int k) const
  {
    std::map<size_t, Keyframe> out;
    for (const auto & [key, kf] : recipe_.overrides()) {
      if (static_cast<int>(key.first) == k) {out[key.second] = kf;}
    }
    return out;
  }

  void send_overrides(int k, const std::map<size_t, Keyframe> & ov)
  {
    std::vector<double> flat;
    for (const auto & [i, kf] : ov) {
      flat.insert(flat.end(), {static_cast<double>(i), kf.t, kf.left.x, kf.left.dy, kf.left.z, kf.right.x,
          kf.right.dy, kf.right.z});
    }
    const std::string name = "editados." + ClimbRecipe::phases()[k].name;
    set_remote({rclcpp::Parameter(name, flat)}, [this, k, ov](bool ok) {
        if (ok) {
          recipe_.clear_overrides(k);
          for (const auto & [i, kf] : ov) {recipe_.set_override(k, i, kf);}
          unsaved_ = true;
        }
        refresh();
      });
  }

  // ---------------- Preview (twin) and margins ----------------

  void build_preview()
  {
    preview_ = recipe_.densify(recipe_.phase_keyframes(phase_), recipe_.scalar("comun.dt"));
    preview_.insert(preview_.begin(), EmotePoint{0.0, positions(recipe_.phase_start(phase_))});
    preview_q_.clear();
    std::vector<double> margin(joints_.size(), 1e9);
    std::string unreachable;
    for (const auto & p : preview_) {
      std::vector<double> q;
      for (const auto & leg : robot_cfg_.legs) {
        std::vector<double> lq(leg.joints.size(), 0.0);
        const double * f = &p.positions[leg.index * 3];
        if (!ik_->solve(leg, f[0], f[1], f[2], lq) && unreachable.empty()) {
          unreachable = QString("t %1 s: la pierna %2 no llega").arg(fmt(p.t, 1))
            .arg(QString::fromStdString(leg.name)).toStdString();
        }
        q.insert(q.end(), lq.begin(), lq.end());
      }
      for (size_t j = 0; j < q.size() && j < limits_.size(); ++j) {
        margin[j] = std::min({margin[j], q[j] - limits_[j].lower, limits_[j].upper - q[j]});
      }
      preview_q_.push_back(q);
    }
    QStringList parts;
    for (size_t j = 0; j < limits_.size(); ++j) {
      const double deg = margin[j] * 180.0 / M_PI;
      const QString color = deg < 0 ? "#b00020" : deg < 5 ? "#b05000" : "#1e5a8a";
      parts << QString("<span style='color:%1'>%2 %3°</span>").arg(color)
        .arg(QString::fromStdString(joints_[j]).replace("_joint", "")).arg(fmt(deg, 1));
    }
    margins_->setText(limits_.empty() ? "Sin robot_description: no hay márgenes" :
      "<b>Margen mínimo a los límites del URDF en esta fase:</b> " + parts.join(" · ") +
      (unreachable.empty() ? QString() : "<br><span style='color:#b00020'>" +
      QString::fromStdString(unreachable) + "</span>"));
    slider_->setMaximum(std::max(0, static_cast<int>(preview_.size()) - 1));
    publish_twin();
  }

  std::vector<double> positions(const Keyframe & k) const
  {
    const double yl = recipe_.scalar("comun.ref_y_izq"), yr = recipe_.scalar("comun.ref_y_der");
    return {k.left.x, yl + k.left.dy, k.left.z, k.right.x, yr - k.right.dy, k.right.z};
  }

  void preview_tick()
  {
    if (playing_preview_) {
      if (slider_->value() >= slider_->maximum()) {
        playing_preview_ = false;
        play_->setText("▶ Reproducir");
      } else {
        slider_->setValue(slider_->value() + 1);  // dt = 0.1 s = this timer
      }
    }
    publish_twin();
  }

  void publish_twin()
  {
    const int i = slider_->value();
    if (i < 0 || i >= static_cast<int>(preview_q_.size())) {return;}
    preview_t_->setText(QString("t = %1 / %2 s").arg(fmt(preview_[i].t, 1)).arg(fmt(preview_.back().t, 1)));
    sensor_msgs::msg::JointState js;
    js.header.stamp = node_->now();
    js.name = joints_;
    js.position = preview_q_[i];
    twin_pub_->publish(js);
  }

  // ---------------- Robot ----------------

  void tick()
  {
    rclcpp::spin_some(node_);
    const bool alive = last_state_.nanoseconds() > 0 && (node_->now() - last_state_).seconds() < 2.0;
    if (alive && !synced_ && !syncing_) {sync_from_robot();}
    link_->setText(alive ? (synced_ ? "Conectado al robot" : "Conectado; leyendo los parámetros del robot...") :
      "Sin climb_tuner: en la Pi, `calleja climb` (y ROS_STATIC_PEERS / robot_ip si no lo ve)");
    link_->setStyleSheet(alive && synced_ ? "color: #1e8a5a; font-weight: bold;" : "color: #b00020; font-weight: bold;");
  }

  // Read every recipe parameter of the robot (it may have loaded a saved recipe) into the local copy.
  void sync_from_robot()
  {
    if (!params_->service_is_ready()) {return;}
    syncing_ = true;
    std::vector<std::string> names{"velocidad"};
    for (const auto & s : ClimbRecipe::common()) {names.push_back("comun." + s.name);}
    for (const auto & ph : ClimbRecipe::phases()) {
      for (const auto & s : ph.params) {names.push_back("fase." + ph.name + "." + s.name);}
      names.push_back("editados." + ph.name);
    }
    params_->get_parameters(names, [this](std::shared_future<std::vector<rclcpp::Parameter>> f) {
        const auto ps = f.get();
        for (const auto & p : ps) {
          const auto & n = p.get_name();
          const auto v = to_vector(p);
          if (n == "velocidad" && !v.empty()) {speed_->setValue(v.front());}
          if (n.rfind("fase.", 0) == 0 && !v.empty()) {recipe_.set(n.substr(5), v);}
          if (n.rfind("comun.", 0) == 0 && !v.empty()) {recipe_.set(n, v);}
          if (n.rfind("editados.", 0) == 0) {
            const auto & phs = ClimbRecipe::phases();
            for (size_t k = 0; k < phs.size(); ++k) {
              if (phs[k].name != n.substr(9)) {continue;}
              recipe_.clear_overrides(k);
              for (size_t i = 0; i + 8 <= v.size(); i += 8) {
                recipe_.set_override(k, static_cast<size_t>(v[i]),
                  Keyframe{v[i + 1], {v[i + 2], v[i + 3], v[i + 4]}, {v[i + 5], v[i + 6], v[i + 7]}});
              }
            }
          }
        }
        synced_ = ps.size() > 1;
        syncing_ = false;
        log(synced_ ? "Parámetros leídos del robot" : "No se pudieron leer los parámetros del robot");
        select_phase(phase_);
      });
  }

  void set_remote(const std::vector<rclcpp::Parameter> & ps, std::function<void(bool)> done)
  {
    if (!synced_) {
      log("Todavía no hay conexión con climb_tuner: no se cambia nada");
      done(false);
      return;
    }
    params_->set_parameters_atomically(ps, [this, done](std::shared_future<rcl_interfaces::msg::SetParametersResult> f) {
        const auto r = f.get();
        if (!r.successful) {log("El robot no lo acepta: " + r.reason);}
        done(r.successful);
      });
  }

  void command(const std::string & c)
  {
    std_msgs::msg::String m;
    m.data = c;
    command_pub_->publish(m);
    if (c != "parar") {log("> " + c);} else {log("> PARAR");}
  }

  void note(const std::string & verdict)
  {
    std_msgs::msg::String m;
    m.data = verdict + ": " + note_->text().toStdString();
    note_pub_->publish(m);
    log("Anotado: " + m.data);
    note_->clear();
  }

  void on_state(const std::string & json)
  {
    last_state_ = node_->now();
    const auto o = QJsonDocument::fromJson(QByteArray::fromStdString(json)).object();
    const QString estado = o["estado"].toString();
    const int fase = o["fase"].toInt(-1);
    running_phase_ = estado == "ejecutando" || estado == "pausa" ? fase : -1;
    at_start_ = o["en_inicio_de"].toInt(-1);
    const double t = o["t"].toDouble(), total = o["t_total"].toDouble();
    const int n = static_cast<int>(ClimbRecipe::phases().size());
    const int done = o["ultima_fase_hecha"].toInt(-1);
    const QString phase_name = running_phase_ >= 0 && running_phase_ < n ?
      QString::fromStdString(ClimbRecipe::phases()[running_phase_].title) : QString("-");
    state_->setText(QString("<b>%1</b> · fase en curso: %2 · última hecha: %3%4").arg(estado).arg(phase_name)
        .arg(done >= 0 && done < n ? QString::fromStdString(ClimbRecipe::phases()[done].title) : QString("-"))
        .arg(o["limites"].toBool() ? "" : " · <span style='color:#b00020'>el robot no tiene los límites</span>"));
    progress_->setMaximum(1000);
    progress_->setValue(total > 0 ? static_cast<int>(1000 * t / total) : 0);
    progress_->setFormat(total > 0 ? QString("%1 / %2 s").arg(fmt(t, 1)).arg(fmt(total, 1)) : QString("-"));
    message_->setText(o["mensaje"].toString());
    update_phase_list();
  }

  void on_log(const rcl_interfaces::msg::Log & m)
  {
    if (m.level < rcl_interfaces::msg::Log::WARN) {return;}
    if (m.name.find("kinematic_translator") == std::string::npos && m.name.find("climb_tuner") == std::string::npos) {
      return;
    }
    log("[" + m.name + "] " + m.msg);
  }

  void log(const std::string & text)
  {
    log_->appendPlainText(QString("%1  %2").arg(QTime::currentTime().toString("HH:mm:ss"))
      .arg(QString::fromStdString(text)));
  }

  // ---------------- Save ----------------

  void save()
  {
    if (!save_client_->service_is_ready()) {
      log("climb_tuner/guardar no está disponible");
      return;
    }
    save_client_->async_send_request(std::make_shared<std_srvs::srv::Trigger::Request>(),
      [this](rclcpp::Client<std_srvs::srv::Trigger>::SharedFuture f) {
        const auto r = f.get();
        log(std::string(r->success ? "Guardado en el robot: " : "Error al guardar en el robot: ") + r->message);
        if (!r->success) {return;}
        unsaved_ = false;
        save_local();
      });
  }

  // The same recipe and emote in this computer's repository (the robot wrote its own copy).
  void save_local()
  {
    const std::time_t t = std::time(nullptr);
    std::ostringstream stamp;
    stamp << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M:%S");
    if (!local_recipe_.empty()) {
      std::ofstream f(local_recipe_);
      f << stair_climber_locomotion::recipe_to_yaml(recipe_,
        "Receta de la subida del robot real (stair_climber_locomotion climb_tuner), guardada el " + stamp.str() +
        ".\nFases y significado de cada parámetro: README de stair_climber_locomotion (calibrador de la subida).");
      log(f ? "Copia local de la receta: " + local_recipe_ : "No se pudo escribir " + local_recipe_);
    }
    if (!local_emotes_.empty()) {
      std::ifstream in(local_emotes_);
      std::stringstream text;
      text << in.rdbuf();
      const auto pts = recipe_.densify(recipe_.sequence(0, ClimbRecipe::phases().size() - 1),
          recipe_.scalar("comun.dt"));
      std::ofstream out(local_emotes_);
      out << stair_climber_locomotion::replace_emote(text.str(), emote_name_, pts,
        "Subida del robot real ajustada fase a fase con climb_tuner (" + stamp.str().substr(0, 16) +
        "). Receta: config/climb_178_real.yaml.");
      log(out ? "Copia local del emote " + emote_name_ + ": " + local_emotes_ : "No se pudo escribir " + local_emotes_);
    }
  }

  rclcpp::Node::SharedPtr node_;
  pluginlib::ClassLoader<lsrc_mov_control::LegIK> ik_loader_;
  std::shared_ptr<lsrc_mov_control::LegIK> ik_;
  lsrc_mov_control::RobotConfig robot_cfg_;
  std::vector<std::string> joints_;
  std::vector<Limit> limits_;
  std::string tuner_, local_recipe_, local_emotes_, emote_name_;
  ClimbRecipe recipe_;
  int phase_{0}, running_phase_{-1}, at_start_{-1};
  bool synced_{false}, syncing_{false}, unsaved_{false}, filling_table_{false}, playing_preview_{false};
  rclcpp::Time last_state_{0, 0, RCL_ROS_TIME};
  std::vector<EmotePoint> preview_;
  std::vector<std::vector<double>> preview_q_;

  std::shared_ptr<rclcpp::AsyncParametersClient> params_;
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr save_client_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr command_pub_, note_pub_;
  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr twin_pub_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr state_sub_;
  rclcpp::Subscription<rcl_interfaces::msg::Log>::SharedPtr rosout_sub_;

  QLabel * link_{}, * phase_title_{}, * phase_help_{}, * margins_{}, * total_{}, * preview_t_{}, * state_{},
  * message_{};
  QListWidget * phase_list_{};
  QGridLayout * param_grid_{};
  std::vector<std::pair<QLineEdit *, std::string>> fields_;
  QCheckBox * symmetric_{}, * pause_{};
  QTableWidget * table_{};
  QPushButton * play_{};
  QSlider * slider_{};
  QDoubleSpinBox * speed_{};
  QProgressBar * progress_{};
  QLineEdit * note_{};
  QPlainTextEdit * log_{};
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  QApplication app(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("climb_tuner_gui");
  ClimbTunerWindow w(node);
  w.show();
  const int ret = app.exec();
  rclcpp::shutdown();
  return ret;
}
