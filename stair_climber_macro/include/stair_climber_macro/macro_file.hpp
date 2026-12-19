// Macro of Calleja: the commands of an expert teleoperation, as a list of segments.
//
//   nombre: escalera_1
//   grabada: 2026-12-18 18:40:12
//   tramos:
//     - {tipo: avanzar, duracion_s: 3.10, vx: 0.5, wz: 0.0, sonar_ini: 0.352, sonar_fin: 0.220}
//     - {tipo: pausa, duracion_s: 1.20, vx: 0.0, wz: 0.0, sonar_ini: 0.220, sonar_fin: 0.219}
//     - {tipo: emote, nombre: climb_178_real, duracion_s: 85.30, resultado: ok}
//
// tipo: avanzar | retroceder | girar_izq | girar_der | pausa (cmd_vel vx, wz during duracion_s) or emote.
// sonar_* (m, /front_distance at the start and end of the segment) are only informative.

#ifndef STAIR_CLIMBER_MACRO__MACRO_FILE_HPP_
#define STAIR_CLIMBER_MACRO__MACRO_FILE_HPP_

#include <string>
#include <vector>

namespace stair_climber_macro
{

struct Segment
{
  std::string type;             // avanzar, retroceder, girar_izq, girar_der, pausa, emote
  double duration_s{0.0};
  double vx{0.0};               // m/s
  double wz{0.0};               // rad/s
  double sonar_start{0.0};      // m (NaN if there was no reading)
  double sonar_end{0.0};
  std::string emote;            // emote name (type emote)
  std::string result;           // emote: ok | cancelado | fallo
};

struct Macro
{
  std::string name;
  std::string recorded;
  std::vector<Segment> segments;
};

bool is_motion(const std::string & type);
std::string to_yaml(const Macro & macro);
// Throws std::runtime_error with the reason if the file is not a valid macro.
Macro load_macro(const std::string & path);
// Writes path atomically (temporary file + rename), so a crash never leaves half a file.
void save_macro(const Macro & macro, const std::string & path);

}  // namespace stair_climber_macro

#endif  // STAIR_CLIMBER_MACRO__MACRO_FILE_HPP_
