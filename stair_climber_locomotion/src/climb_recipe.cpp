// Stair climb split into phases (see climb_recipe.hpp). The defaults rebuild the climb_178 emote (Gazebo,
// 2026-12-13): every value below is the one of that emote, already with the new head (z 2.9 mm lower).
#include "stair_climber_locomotion/climb_recipe.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace stair_climber_locomotion
{

namespace
{

// Walking cycle (the forward gait of the simulation): lift, swing ahead, put down, push back (stance).
std::vector<ParamSpec> cycle_params(double cycles, const std::string & what)
{
  return {
    {"ciclos", {cycles}, 0, 40, "", "Ciclos de marcha " + what, true},
    {"x_apoyo", {15.0}, -40, 40, "mm", "x del pie al apoyarlo (delante del eje de la cadera)"},
    {"x_final", {-10.0}, -60, 20, "mm", "x del pie al acabar el empuje"},
    {"apertura", {80.0}, 0, 110, "mm", "Apertura de la cadera (dy)"},
    {"z", {-45.4}, -80, -20, "mm", "z del pie apoyado (relativa al eje de la cadera)"},
    {"z_aire", {-17.9}, -60, 10, "mm", "z del pie en el aire"},
    {"t_subir", {0.4}, 0.1, 3, "s", "Duración de levantar el pie"},
    {"t_adelantar", {0.5}, 0.1, 3, "s", "Duración de llevar el pie adelante"},
    {"t_bajar", {0.3}, 0.1, 3, "s", "Duración de bajar el pie"},
    {"t_empuje", {0.8}, 0.2, 5, "s", "Duración del empuje (más = empuje más lento)"},
  };
}

std::vector<PhaseSpec> make_phases()
{
  std::vector<PhaseSpec> p;
  p.push_back({"aproximacion", "1. Aproximación y cuadrarse",
      "Ciclos de marcha hasta la contrahuella. Cuando la cabeza toca la pared, los empujes siguientes la cuadran.",
      cycle_params(16, "(aproximación + cuadrarse contra la contrahuella)")});
  p.push_back({"pies_delante", "2a. Adelantar los pies",
      "Cada pie (primero el izquierdo) sube, se adelanta con la cadera abierta y apoya, listo para empujar.",
      {
        {"x", {12.0}, -60, 40, "mm", "x del pie adelantado"},
        {"apertura", {80.0}, 0, 110, "mm", "Apertura de la cadera del pie adelantado"},
        {"z_aire", {-24.9}, -60, 10, "mm", "z del pie en el aire"},
        {"z_apoyo", {-46.9}, -90, -20, "mm", "z del pie al apoyarlo"},
        {"t_subir", {0.6}, 0.1, 5, "s", "Duración de levantar cada pie"},
        {"t_adelantar", {1.0}, 0.1, 5, "s", "Duración de adelantarlo"},
        {"t_bajar", {0.8}, 0.1, 5, "s", "Duración de bajarlo"},
      }});
  p.push_back({"empuje_cadera", "2b. Empujar cerrando la cadera",
      "Los dos pies empujan hacia abajo mientras la cadera se cierra: la cabeza empieza a subir por la pared.",
      {
        {"x", {-50.0}, -120, 20, "mm", "x de los pies durante el empuje (más negativo = centro de masas más adelante)"},
        {"aperturas", {62, 52, 35, 15, 0}, 0, 110, "mm", "Apertura de la cadera en cada punto", false, 1, 10},
        {"z", {-59.9, -71.9, -83.9, -95.9, -107.9}, -245, -20, "mm", "z de los pies en cada punto", false, 1, 10},
        {"tiempos", {2, 2, 2, 2, 1.5}, 0.1, 10, "s", "Duración hasta cada punto", false, 1, 10},
      }});
  p.push_back({"empuje_fondo", "2c. Empuje a fondo",
      "Las piernas se estiran hasta el pie más hondo: la cabeza sube hasta quedar por encima de la huella.",
      {
        {"z_fondo", {-239.0}, -260, -100, "mm", "z final de los pies (pierna casi estirada)"},
        {"deriva_x", {0.0}, -80, 40, "mm",
          "Cuánto se mueven los pies en x durante el empuje (negativo = hacia atrás: empuja el cuerpo contra la pared)"},
        {"duracion", {7.31}, 1, 30, "s", "Duración del empuje (más = más lento)"},
      }});
  p.push_back({"avance", "3. Avanzar y bajar la cabeza",
      "Con la cabeza sobre la huella, los pies van hacia atrás (el cuerpo avanza) y la cabeza baja plana sobre la huella.",
      {
        {"x_avance", {-90.0}, -140, 0, "mm", "x de los pies al avanzar"},
        {"z_avance", {-239.0}, -260, -100, "mm", "z de los pies al avanzar"},
        {"s_por_mm", {0.08}, 0.01, 0.5, "s/mm", "Segundos por mm de avance (más = más lento)"},
        {"x_bajo", {-115.0}, -150, 0, "mm", "x de los pies al bajar la cabeza (en el suelo de abajo)"},
        {"z_bajo", {-220.9}, -260, -100, "mm", "z de los pies al bajar la cabeza"},
        {"t_bajar", {2.0}, 0.2, 10, "s", "Duración de bajar la cabeza"},
        {"t_espera", {1.0}, 0, 10, "s", "Pausa al acabar"},
      }});
  p.push_back({"repisar", "4. Re-pisar y empujar",
      "Cada pie (primero el izquierdo) se adelanta; luego los dos empujan hacia atrás: el cuerpo avanza sobre la huella.",
      {
        {"empujes", {3}, 0, 10, "", "Número de ciclos re-pisar + empujar", true},
        {"x_repisar", {-15.0}, -120, 20, "mm", "x del pie re-pisado"},
        {"z_levantar", {-202.9}, -250, -60, "mm", "z del pie levantado al re-pisar"},
        {"z_repisar", {-220.9}, -260, -100, "mm", "z del pie re-pisado"},
        {"t_levantar", {0.8}, 0.1, 5, "s", "Duración de levantar el pie"},
        {"t_adelantar", {1.2}, 0.1, 5, "s", "Duración de adelantarlo"},
        {"t_bajar", {0.8}, 0.1, 5, "s", "Duración de bajarlo"},
        {"t_espera", {1.0}, 0, 5, "s", "Pausa después de cada pie"},
        {"x_empuje", {-30, -60, -90}, -150, 20, "mm", "x intermedias del empuje (solo las < x_repisar)", false, 0, 10},
        {"x_fin", {-100.0}, -150, 0, "mm", "x de los pies al acabar el empuje"},
        {"z_empuje", {-226.9}, -260, -100, "mm", "z de los pies durante el empuje"},
        {"s_por_mm", {0.08}, 0.01, 0.5, "s/mm", "Segundos por mm de empuje (velocidad del empuje; más = más lento)"},
      }});
  p.push_back({"recoger", "5. Recoger las piernas",
      "El cuerpo baja sobre la huella y cada pierna (primero la izquierda) sube por encima de la arista y apoya arriba.",
      {
        {"z_cuerpo", {-195.9}, -250, -60, "mm", "z de los pies al bajar el cuerpo"},
        {"t_bajar_cuerpo", {2.0}, 0.1, 10, "s", "Duración de bajar el cuerpo"},
        {"apertura_subir", {20.0}, 0, 110, "mm", "Apertura de la cadera al subir la pierna"},
        {"z_aire", {-24.9}, -120, 10, "mm", "z del pie al pasar por encima de la arista"},
        {"x_colocar", {15.0}, -60, 40, "mm", "x del pie apoyado en la huella"},
        {"apertura_colocar", {80.0}, 0, 110, "mm", "Apertura de la cadera del pie apoyado"},
        {"z_apoyo", {-45.4}, -90, -20, "mm", "z del pie apoyado en la huella"},
        {"t_subir", {1.5}, 0.1, 10, "s", "Duración de subir cada pierna"},
        {"t_adelantar", {1.5}, 0.1, 10, "s", "Duración de llevarla adelante"},
        {"t_bajar", {1.0}, 0.1, 10, "s", "Duración de apoyarla"},
      }});
  p.push_back({"final", "6. Ciclos finales y standby",
      "Unos ciclos de marcha sobre la huella y vuelta a la postura de marcha.", cycle_params(4, "al acabar")});
  return p;
}

std::vector<ParamSpec> make_common()
{
  return {
    {"standby_x", {2.5}, -40, 40, "mm", "x del standby de marcha (inicio y final de la subida)"},
    {"standby_apertura", {80.0}, 0, 110, "mm", "Apertura de la cadera del standby"},
    {"standby_z", {-45.4}, -80, -20, "mm", "z del standby"},
    {"ref_y_izq", {37.57}, 0, 80, "mm", "y del pie izquierdo con la cadera cerrada (apertura 0)"},
    {"ref_y_der", {-38.09}, -80, 0, "mm", "y del pie derecho con la cadera cerrada"},
    {"dt", {0.1}, 0.02, 0.5, "s", "Separación de los puntos del emote"},
  };
}

// Rounds to 2 decimals from the exact binary value (as Python's round(v, 2), used by the original generator).
double round2(double v)
{
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.2f", v);
  return std::strtod(buf, nullptr);
}

}  // namespace

const std::vector<PhaseSpec> & ClimbRecipe::phases()
{
  static const auto p = make_phases();
  return p;
}

const std::vector<ParamSpec> & ClimbRecipe::common()
{
  static const auto c = make_common();
  return c;
}

ClimbRecipe::ClimbRecipe()
{
  for (const auto & s : common()) {values_["comun." + s.name] = s.def;}
  for (const auto & ph : phases()) {
    for (const auto & s : ph.params) {values_[ph.name + "." + s.name] = s.def;}
  }
}

std::string ClimbRecipe::set(const std::string & full_name, const std::vector<double> & value)
{
  const auto dot = full_name.find('.');
  if (dot == std::string::npos || !values_.count(full_name)) {return "parámetro desconocido: " + full_name;}
  const std::string group = full_name.substr(0, dot), name = full_name.substr(dot + 1);
  const ParamSpec * spec = nullptr;
  if (group == "comun") {
    for (const auto & s : common()) {if (s.name == name) {spec = &s;}}
  } else {
    for (const auto & ph : phases()) {
      if (ph.name != group) {continue;}
      for (const auto & s : ph.params) {if (s.name == name) {spec = &s;}}
    }
  }
  if (!spec) {return "parámetro desconocido: " + full_name;}
  if (value.size() < spec->min_len || value.size() > spec->max_len) {
    std::ostringstream os;
    os << full_name << ": hace falta entre " << spec->min_len << " y " << spec->max_len << " valores";
    return os.str();
  }
  for (double v : value) {
    if (!std::isfinite(v) || v < spec->min || v > spec->max) {
      std::ostringstream os;
      os << full_name << ": cada valor debe estar en [" << spec->min << ", " << spec->max << "] " << spec->unit;
      return os.str();
    }
    if (spec->integer && v != std::floor(v)) {return full_name + ": tiene que ser un número entero";}
  }
  values_[full_name] = value;
  return "";
}

const std::vector<double> & ClimbRecipe::get(const std::string & full_name) const
{
  const auto it = values_.find(full_name);
  if (it == values_.end()) {throw std::out_of_range("climb recipe: no parameter " + full_name);}
  return it->second;
}

void ClimbRecipe::clear_overrides(size_t phase)
{
  for (auto it = overrides_.begin(); it != overrides_.end(); ) {
    it = it->first.first == phase ? overrides_.erase(it) : std::next(it);
  }
}

Foot ClimbRecipe::standby() const
{
  return {scalar("comun.standby_x"), scalar("comun.standby_apertura"), scalar("comun.standby_z")};
}

std::vector<Keyframe> ClimbRecipe::build(size_t k, const Keyframe & start) const
{
  const auto & ph = phases().at(k);
  const std::string p = ph.name + ".";
  auto v = [&](const std::string & n) {return scalar(p + n);};
  auto both = [](double t, const Foot & f) {return Keyframe{t, f, f};};
  std::vector<Keyframe> kf{Keyframe{0.0, start.left, start.right}};

  auto cycles = [&](int n) {
      const double a = v("t_subir"), b = v("t_adelantar"), c = v("t_bajar");
      const double dy = v("apertura"), z = v("z"), z_air = v("z_aire"), x_td = v("x_apoyo");
      double t = kf.back().t;
      Foot cur = kf.back().left;
      for (int i = 0; i < n; ++i) {
        kf.push_back(both(t + a, {cur.x, dy, z_air}));
        kf.push_back(both(t + a + b, {x_td, dy, z_air}));
        kf.push_back(both(t + a + b + c, {x_td, dy, z}));
        t += a + b + c + v("t_empuje");
        cur = {v("x_final"), dy, z};
        kf.push_back(both(t, cur));
      }
    };

  if (ph.name == "aproximacion") {
    cycles(static_cast<int>(v("ciclos")));
  } else if (ph.name == "pies_delante") {
    const double a = v("t_subir"), b = v("t_adelantar"), c = v("t_bajar");
    const Foot L0 = start.left, R0 = start.right;
    const Foot upn{v("x"), v("apertura"), v("z_aire")}, dn{v("x"), v("apertura"), v("z_apoyo")};
    kf.push_back({a, {L0.x, L0.dy, v("z_aire")}, R0});
    kf.push_back({a + b, upn, R0});
    kf.push_back({a + b + c, dn, R0});
    kf.push_back({2 * a + b + c, dn, {R0.x, R0.dy, v("z_aire")}});
    kf.push_back({2 * a + 2 * b + c, dn, upn});
    kf.push_back({2 * (a + b + c), dn, dn});
  } else if (ph.name == "empuje_cadera") {
    const auto & dys = get(p + "aperturas"), & zs = get(p + "z"), & ts = get(p + "tiempos");
    const size_t n = std::min({dys.size(), zs.size(), ts.size()});
    double t = 0.0;
    for (size_t i = 0; i < n; ++i) {
      t += ts[i];
      kf.push_back(both(t, {v("x"), dys[i], zs[i]}));
    }
  } else if (ph.name == "empuje_fondo") {
    kf.push_back(both(v("duracion"), {start.left.x + v("deriva_x"), start.left.dy, v("z_fondo")}));
  } else if (ph.name == "avance") {
    double t = std::abs(v("x_avance") - start.left.x) * v("s_por_mm");
    kf.push_back(both(t, {v("x_avance"), start.left.dy, v("z_avance")}));
    t += v("t_bajar");
    kf.push_back(both(t, {v("x_bajo"), start.left.dy, v("z_bajo")}));
    t += v("t_espera");
    kf.push_back(both(t, {v("x_bajo"), start.left.dy, v("z_bajo")}));
  } else if (ph.name == "repisar") {
    const double a = v("t_levantar"), b = v("t_adelantar"), c = v("t_bajar"), hold = v("t_espera");
    const double dy = start.left.dy;
    double t = 0.0;
    for (int i = 0; i < static_cast<int>(v("empujes")); ++i) {
      const Foot o = kf.back().left, n{v("x_repisar"), dy, v("z_repisar")};
      const std::vector<std::pair<double, Foot>> seq{
        {a, {o.x, dy, v("z_levantar")}}, {a + b, {v("x_repisar"), dy, v("z_levantar")}}, {a + b + c, n}};
      for (const auto & [dt, f] : seq) {kf.push_back({t + dt, f, o});}
      t = kf.back().t + hold;
      kf.push_back({t, n, o});
      for (const auto & [dt, f] : seq) {kf.push_back({t + dt, n, f});}
      t = kf.back().t + hold;
      kf.push_back(both(t, n));
      double x0 = v("x_repisar");
      std::vector<double> xs;
      for (double x : get(p + "x_empuje")) {if (x < v("x_repisar")) {xs.push_back(x);}}
      xs.push_back(v("x_fin"));
      for (double xp : xs) {
        t += std::abs(xp - x0) * v("s_por_mm");
        x0 = xp;
        kf.push_back(both(round2(t), {xp, dy, v("z_empuje")}));
      }
    }
  } else if (ph.name == "recoger") {
    const double a = v("t_subir"), b = v("t_adelantar"), c = v("t_bajar"), t = v("t_bajar_cuerpo");
    const Foot st{start.left.x, start.left.dy, v("z_cuerpo")};
    const Foot up{start.left.x, v("apertura_subir"), v("z_aire")};
    const Foot pl{v("x_colocar"), v("apertura_colocar"), v("z_aire")};
    const Foot dn{v("x_colocar"), v("apertura_colocar"), v("z_apoyo")};
    kf.push_back(both(t, st));
    kf.push_back({t + a, up, st});
    kf.push_back({t + a + b, pl, st});
    kf.push_back({t + a + b + c, dn, st});
    kf.push_back({t + 2 * a + b + c, dn, up});
    kf.push_back({t + 2 * a + 2 * b + c, dn, pl});
    kf.push_back({t + 2 * (a + b + c), dn, dn});
  } else if (ph.name == "final") {
    cycles(static_cast<int>(v("ciclos")));
    const double a = v("t_subir"), b = v("t_adelantar"), c = v("t_bajar"), t = kf.back().t;
    const Foot cur = kf.back().left, sb = standby();
    kf.push_back(both(t + a, {cur.x, cur.dy, v("z_aire")}));
    kf.push_back(both(t + a + b, {sb.x, sb.dy, v("z_aire")}));
    kf.push_back(both(t + a + b + c, sb));
  }
  return kf;
}

std::vector<Keyframe> ClimbRecipe::generated_keyframes(size_t k) const
{
  return build(k, phase_start(k));
}

std::vector<Keyframe> ClimbRecipe::phase_keyframes(size_t k) const
{
  auto kf = generated_keyframes(k);
  for (const auto & [key, o] : overrides_) {
    if (key.first == k && key.second >= 1 && key.second < kf.size()) {kf[key.second] = o;}
  }
  return kf;
}

Keyframe ClimbRecipe::phase_start(size_t k) const
{
  if (k == 0) {
    const Foot s = standby();
    return {0.0, s, s};
  }
  const auto prev = phase_keyframes(k - 1);
  return {0.0, prev.back().left, prev.back().right};
}

std::vector<Keyframe> ClimbRecipe::sequence(size_t first, size_t last) const
{
  std::vector<Keyframe> out;
  double offset = 0.0;
  for (size_t k = first; k <= last && k < phases().size(); ++k) {
    const auto kf = phase_keyframes(k);
    for (size_t i = (out.empty() ? 0 : 1); i < kf.size(); ++i) {
      Keyframe f = kf[i];
      f.t += offset;
      out.push_back(f);
    }
    offset = out.back().t;
  }
  return out;
}

std::vector<EmotePoint> ClimbRecipe::densify(const std::vector<Keyframe> & kf, double dt) const
{
  std::vector<EmotePoint> pts;
  const double yl = scalar("comun.ref_y_izq"), yr = scalar("comun.ref_y_der");
  for (size_t i = 0; i + 1 < kf.size(); ++i) {
    const Keyframe & a = kf[i], & b = kf[i + 1];
    const int n = std::max(1, static_cast<int>(std::nearbyint((b.t - a.t) / dt)));
    for (int k = 1; k <= n; ++k) {
      const double s = static_cast<double>(k) / n;
      auto lerp = [s](double p, double q) {return round2(p + s * (q - p));};
      const double dyl = a.left.dy + s * (b.left.dy - a.left.dy), dyr = a.right.dy + s * (b.right.dy - a.right.dy);
      pts.push_back({round2(a.t + s * (b.t - a.t)), {
          lerp(a.left.x, b.left.x), round2(yl + dyl), lerp(a.left.z, b.left.z),
          lerp(a.right.x, b.right.x), round2(yr - dyr), lerp(a.right.z, b.right.z)}});
    }
  }
  return pts;
}

namespace
{

// Shortest text that reads back as the same double, always with a decimal point (stays a double parameter).
std::string num(double v)
{
  std::ostringstream x;
  x << std::setprecision(10) << v;
  std::string s = x.str();
  if (s.find_first_of(".en") == std::string::npos) {s += ".0";}
  return s;
}

std::string join(const std::vector<double> & v)
{
  std::string out;
  for (size_t i = 0; i < v.size(); ++i) {out += (i ? ", " : "") + num(v[i]);}
  return out;
}

}  // namespace

std::string recipe_to_yaml(const ClimbRecipe & r, const std::string & header)
{
  std::ostringstream os;
  std::istringstream h(header);
  for (std::string l; std::getline(h, l); ) {os << "# " << l << "\n";}
  os << "/**:\n  ros__parameters:\n    comun:\n";
  for (const auto & s : ClimbRecipe::common()) {
    os << "      " << s.name << ": " << num(r.scalar("comun." + s.name)) << "\n";
  }
  os << "    fase:\n";
  for (const auto & ph : ClimbRecipe::phases()) {
    os << "      " << ph.name << ":\n";
    for (const auto & s : ph.params) {
      const auto & v = r.get(ph.name + "." + s.name);
      os << "        " << s.name << ": " << (s.is_list() ? "[" + join(v) + "]" : num(v.front())) << "\n";
    }
  }
  // editados: one flat list per edited phase, groups of 8 (index, t, left x dy z, right x dy z). Phases without
  // edits are left out (the ROS 2 YAML parser does not take empty lists).
  std::ostringstream ed;
  for (size_t k = 0; k < ClimbRecipe::phases().size(); ++k) {
    std::vector<double> flat;
    for (const auto & [key, kf] : r.overrides()) {
      if (key.first != k) {continue;}
      flat.insert(flat.end(), {static_cast<double>(key.second), kf.t, kf.left.x, kf.left.dy, kf.left.z,
          kf.right.x, kf.right.dy, kf.right.z});
    }
    if (!flat.empty()) {ed << "      " << ClimbRecipe::phases()[k].name << ": [" << join(flat) << "]\n";}
  }
  if (!ed.str().empty()) {os << "    editados:\n" << ed.str();}
  return os.str();
}

std::string replace_emote(const std::string & emotes_text, const std::string & name,
  const std::vector<EmotePoint> & pts, const std::string & comment)
{
  std::vector<std::string> lines;
  std::istringstream in(emotes_text);
  for (std::string l; std::getline(in, l); ) {lines.push_back(l);}
  const std::string marker = "  # [climb_tuner] " + name;
  size_t begin = lines.size(), end = lines.size();
  for (size_t i = 0; i < lines.size(); ++i) {
    if (lines[i] == marker) {begin = i; break;}
  }
  if (begin < lines.size()) {
    // The block: marker, comment lines, "  <name>:" and the lines indented 4 or more spaces.
    size_t i = begin + 1;
    while (i < lines.size() && lines[i].rfind("  # ", 0) == 0) {++i;}
    if (i < lines.size() && lines[i] == "  " + name + ":") {++i;}
    while (i < lines.size() && (lines[i].rfind("    ", 0) == 0 || lines[i].empty())) {++i;}
    end = i;
  } else {
    while (begin > 0 && lines[begin - 1].empty()) {--begin;}  // append right after the last emote
    end = begin;
    lines.insert(lines.begin() + begin, "");
    ++begin;
    ++end;
  }
  std::ostringstream os;
  os << marker << "\n";
  std::istringstream c(comment);
  for (std::string l; std::getline(c, l); ) {os << "  # " << l << "\n";}
  os << "  " << name << ":\n    points:\n";
  for (const auto & p : pts) {
    os << std::fixed << "    - time_s: " << std::setprecision(2) << p.t << "\n      positions_mm: [";
    for (size_t i = 0; i < p.positions.size(); ++i) {os << (i ? ", " : "") << std::setprecision(1) << p.positions[i];}
    os << "]\n";
  }
  std::ostringstream out;
  for (size_t i = 0; i < begin; ++i) {out << lines[i] << "\n";}
  out << os.str();
  for (size_t i = end; i < lines.size(); ++i) {out << lines[i] << "\n";}
  return out.str();
}

}  // namespace stair_climber_locomotion
