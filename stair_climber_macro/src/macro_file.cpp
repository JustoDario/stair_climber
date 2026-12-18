#include "stair_climber_macro/macro_file.hpp"

#include <yaml-cpp/yaml.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace stair_climber_macro
{

namespace
{

std::string num(double v, int decimals)
{
  if (!std::isfinite(v)) {return ".nan";}
  std::ostringstream o;
  o << std::fixed << std::setprecision(decimals) << v;
  return o.str();
}

}  // namespace

bool is_motion(const std::string & type)
{
  return type == "avanzar" || type == "retroceder" || type == "girar_izq" || type == "girar_der" ||
         type == "pausa";
}

std::string to_yaml(const Macro & macro)
{
  std::ostringstream o;
  o << "# Macro de Calleja grabada con 'calleja grabar' (stair_climber_macro/macro_teleop).\n"
    << "# Se reproduce tramo a tramo con 'calleja play " << macro.name << "'. Se puede editar a mano: duraciones,\n"
    << "# velocidades o borrar tramos. sonar_ini/sonar_fin (m) son solo informativos.\n"
    << "nombre: " << macro.name << "\n"
    << "grabada: '" << macro.recorded << "'\n"
    << "tramos:\n";
  for (const auto & s : macro.segments) {
    if (s.type == "emote") {
      o << "  - {tipo: emote, nombre: " << s.emote << ", duracion_s: " << num(s.duration_s, 2)
        << ", resultado: " << s.result << "}\n";
    } else {
      o << "  - {tipo: " << s.type << ", duracion_s: " << num(s.duration_s, 2) << ", vx: " << num(s.vx, 3)
        << ", wz: " << num(s.wz, 3) << ", sonar_ini: " << num(s.sonar_start, 3) << ", sonar_fin: "
        << num(s.sonar_end, 3) << "}\n";
    }
  }
  return o.str();
}

Macro load_macro(const std::string & path)
{
  YAML::Node root;
  try {
    root = YAML::LoadFile(path);
  } catch (const std::exception & e) {
    throw std::runtime_error("no se puede leer " + path + ": " + e.what());
  }
  Macro m;
  m.name = root["nombre"] ? root["nombre"].as<std::string>() : "";
  m.recorded = root["grabada"] ? root["grabada"].as<std::string>() : "";
  if (!root["tramos"] || !root["tramos"].IsSequence() || root["tramos"].size() == 0) {
    throw std::runtime_error(path + ": no tiene tramos");
  }
  size_t i = 0;
  for (const auto & n : root["tramos"]) {
    ++i;
    const std::string where = "tramo " + std::to_string(i) + ": ";
    Segment s;
    if (!n["tipo"] || !n["duracion_s"]) {throw std::runtime_error(where + "falta tipo o duracion_s");}
    s.type = n["tipo"].as<std::string>();
    s.duration_s = n["duracion_s"].as<double>();
    if (!(s.duration_s >= 0.0)) {throw std::runtime_error(where + "duracion_s no válida");}
    if (s.type == "emote") {
      if (!n["nombre"]) {throw std::runtime_error(where + "emote sin nombre");}
      s.emote = n["nombre"].as<std::string>();
      s.result = n["resultado"] ? n["resultado"].as<std::string>() : "ok";
    } else if (is_motion(s.type)) {
      s.vx = n["vx"] ? n["vx"].as<double>() : 0.0;
      s.wz = n["wz"] ? n["wz"].as<double>() : 0.0;
      s.sonar_start = n["sonar_ini"] ? n["sonar_ini"].as<double>() : std::nan("");
      s.sonar_end = n["sonar_fin"] ? n["sonar_fin"].as<double>() : std::nan("");
    } else {
      throw std::runtime_error(where + "tipo desconocido '" + s.type + "'");
    }
    m.segments.push_back(s);
  }
  return m;
}

void save_macro(const Macro & macro, const std::string & path)
{
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(tmp);
    if (!f) {throw std::runtime_error("no se puede escribir " + tmp);}
    f << to_yaml(macro);
    if (!f) {throw std::runtime_error("error al escribir " + tmp);}
  }
  if (std::rename(tmp.c_str(), path.c_str()) != 0) {
    throw std::runtime_error("no se puede renombrar " + tmp + " a " + path);
  }
}

}  // namespace stair_climber_macro
