// Pure logic of the status LEDs of Calleja (no ROS, no GPIO), so that it can be unit tested.
// It implements the table of the README:
//   green = all good / running, red = error or stop, blue = extra info (network, activity, steps, reason code).
// Inputs: the checks of robot_supervisor (/diagnostics) and the state of the controller ("STATE: reason",
// contract in docs/estado_robot/README.md).
#ifndef STAIR_CLIMBER_LEDS__STATUS_LEDS_LOGIC_HPP_
#define STAIR_CLIMBER_LEDS__STATUS_LEDS_LOGIC_HPP_

#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>

namespace stair_climber_leds
{

enum class Pattern
{
  kOff,
  kOn,
  kSlow,   // 1 Hz: 0.5 s on / 0.5 s off
  kFast,   // 4 Hz: 0.125 s on / 0.125 s off
  kAlt,    // 1 Hz in anti-phase with kSlow (green slow + blue alt = they take turns)
  kCode,   // n blinks of 0.25 s, then a 1.5 s pause, in a loop
  kBeat,   // heartbeat: two 0.1 s flashes (0.25 s apart), then off until 1.5 s (rescue network Calleja-AP)
};

struct Led
{
  Pattern pattern{Pattern::kOff};
  int n{0};  // only for kCode
};

struct Frame
{
  Led green, red, blue;
  int warning{0};      // 1-4: red flashes overlaid every 2 s (section F of the table)
  std::string id;      // row of the table, e.g. "L04" or "E2"
  std::string what;    // short text for the log
};

// Timing of the patterns. t in seconds since the node started.
inline bool pattern_on(const Led & led, double t)
{
  switch (led.pattern) {
    case Pattern::kOff: return false;
    case Pattern::kOn: return true;
    case Pattern::kSlow: return std::fmod(t, 1.0) < 0.5;
    case Pattern::kFast: return std::fmod(t, 0.25) < 0.125;
    case Pattern::kAlt: return std::fmod(t, 1.0) >= 0.5;
    case Pattern::kBeat: {
        const double phase = std::fmod(t, 1.5);
        return phase < 0.1 || (phase >= 0.25 && phase < 0.35);
      }
    case Pattern::kCode: {
        if (led.n <= 0) {return false;}
        const double period = led.n * 0.5 + 1.5;
        const double phase = std::fmod(t, period);
        return phase < led.n * 0.5 && std::fmod(phase, 0.5) < 0.25;
      }
  }
  return false;
}

// k short red flashes (0.1 s, every 0.25 s) at the start of each 2 s period.
inline bool warning_on(int k, double t)
{
  if (k <= 0) {return false;}
  const double phase = std::fmod(t, 2.0);
  return phase < k * 0.25 && std::fmod(phase, 0.25) < 0.1;
}

struct LedLevels
{
  bool green, red, blue;
};

inline LedLevels levels(const Frame & f, double t)
{
  return {pattern_on(f.green, t), pattern_on(f.red, t) || warning_on(f.warning, t), pattern_on(f.blue, t)};
}

// Lamp test at start: green, red, blue, 0.3 s each, twice.
constexpr double kLampTestS = 1.8;
inline LedLevels lamp_test(double t)
{
  const int i = static_cast<int>(t / 0.3) % 3;
  return {i == 0, i == 1, i == 2};
}

// ---- Controller state: "STATE: reason" or "STATE(n): reason" ----

inline std::string trim(std::string s)
{
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {s.pop_back();}
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {s.erase(0, 1);}
  return s;
}

// "FAILED(4): riser not reached" -> "FAILED"
inline std::string state_name(const std::string & msg)
{
  const std::string s = trim(msg.substr(0, msg.find(':')));
  const auto p = s.find('(');
  return p == std::string::npos ? s : trim(s.substr(0, p));
}

// "FAILED(4): ..." -> 4; -1 if there is no "(n)" before the ':'.
inline int explicit_code(const std::string & msg)
{
  const std::string head = msg.substr(0, msg.find(':'));
  const auto p = head.find('(');
  const auto q = head.find(')');
  if (p == std::string::npos || q == std::string::npos || q <= p + 1) {return -1;}
  int n = 0;
  for (size_t i = p + 1; i < q; ++i) {
    if (!std::isdigit(static_cast<unsigned char>(head[i]))) {return -1;}
    n = n * 10 + (head[i] - '0');
  }
  return n;
}

// First whole number in the text, or 0.
inline int first_number(const std::string & s)
{
  for (size_t i = 0; i < s.size(); ++i) {
    if (std::isdigit(static_cast<unsigned char>(s[i]))) {
      int n = 0;
      while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {n = n * 10 + (s[i++] - '0');}
      return n;
    }
  }
  return 0;
}

// Reason of a FAILED message -> blue code 1-9. "FAILED(n)" wins; else, the texts of stairclimber_vision/simple.
inline int failed_code(const std::string & msg)
{
  const int c = explicit_code(msg);
  if (c >= 1 && c <= 9) {return c;}
  auto has = [&msg](const char * s) {return msg.find(s) != std::string::npos;};
  if (has("no obstacle found") || has("could not back off")) {return 1;}
  if (has("cannot go around") || has("in the way while going to the side")) {return 2;}
  if (has("still too close to the obstacle") || has("still in front of the obstacle")) {return 3;}
  if (has("riser not reached") || has("no riser in front")) {return 4;}
  if (has("emote")) {return 5;}
  if (has("onto the tread")) {return 6;}
  return 7;
}

// Steps of a DONE message: "DONE(n)" wins; else, the first number after the ':'.
inline int done_steps(const std::string & msg)
{
  const int c = explicit_code(msg);
  if (c >= 0) {return c;}
  const auto p = msg.find(':');
  return p == std::string::npos ? 0 : first_number(msg.substr(p));
}

inline bool contains(const std::string & s, const char * part) {return s.find(part) != std::string::npos;}

inline bool is_turning(const std::string & s)
{
  return contains(s, "TURN") || s.rfind("FACE", 0) == 0 || contains(s, "ALIGN") || contains(s, "LOOK") ||
         s == "CORRECT";
}

// ---- Checks of robot_supervisor ----

// Same values as diagnostic_msgs/msg/DiagnosticStatus; kMissing = not in /diagnostics.
enum class Level : uint8_t {kOk = 0, kWarn = 1, kError = 2, kStale = 3, kMissing = 255};

// State of calleja-robot, from calleja/robot (only when the supervisor runs as the service calleja-status, with
// run_dir). kUnknown: no such check (supervisor started by hand): the robot is taken as running.
enum class Robot {kUnknown, kRunning, kStopped, kFailed};

struct StatusInputs
{
  bool supervisor_ok{false};     // /diagnostics arriving
  bool supervisor_grace{true};   // node just started: do not blame the supervisor yet
  // Robot checks (calleja/sonar, servos, locomocion, camara). The supervisor already says OK if not required.
  Level sonar{Level::kMissing}, servos{Level::kMissing}, locomotion{Level::kMissing}, camera{Level::kMissing};
  // Network (the "ip" value of calleja/wifi and calleja/tailscale) and Pi.
  bool wifi_connected{false}, tailscale_connected{false};
  bool rescue_ap{false};         // the Pi is the access point Calleja-AP (calleja/wifi "ap" = "si")
  Level power{Level::kOk}, temperature{Level::kOk};
  bool other_warning{false};     // cpu, memoria, disco, nodos, errores_ros or vision not OK
  // Controller: last "STATE: reason" of a controller that is still publishing (empty = none).
  std::string controller_state;
  bool manual_motion{false};     // /cmd_vel != 0 without a controller
  Robot robot{Robot::kUnknown};  // calleja/robot "estado"
  bool building{false};          // calleja/actividad "compilando"
};

inline bool controller_running(const StatusInputs & in)
{
  if (in.controller_state.empty()) {return false;}
  const auto s = state_name(in.controller_state);
  return s != "DONE" && s != "FAILED" && s != "STOPPED";
}

// Error code of section E (1-5), 0 if none, -1 while starting (blue slow).
inline int error_code(const StatusInputs & in)
{
  if (!in.supervisor_ok) {return in.supervisor_grace ? -1 : 5;}
  if (in.robot == Robot::kFailed) {return 6;}
  const Level robot[] = {in.sonar, in.servos, in.locomotion};
  for (int i = 0; i < 3; ++i) {
    if (robot[i] == Level::kError) {return i + 1;}
  }
  // The camera is only an error before the run: during it the controller goes on with the sonar (warning 3).
  const bool before_run = !controller_running(in);
  if (before_run && in.camera == Level::kError) {return 4;}
  for (Level l : robot) {
    if (l == Level::kStale || l == Level::kMissing) {return -1;}
  }
  if (before_run && in.camera == Level::kStale) {return -1;}
  return 0;
}

inline bool bad(Level l) {return l == Level::kWarn || l == Level::kError;}

inline int warning_code(const StatusInputs & in)
{
  if (bad(in.power)) {return 1;}
  if (bad(in.temperature)) {return 2;}
  if (controller_running(in) && (bad(in.camera) || in.camera == Level::kStale)) {return 3;}
  if (in.other_warning) {return 4;}
  return 0;
}

inline Frame decide(const StatusInputs & in)
{
  Frame f;
  f.warning = in.supervisor_ok ? warning_code(in) : 0;
  auto set = [&f](Led g, Led r, Led b, const char * id, const std::string & what) {
      f.green = g; f.red = r; f.blue = b; f.id = id; f.what = what;
    };
  const Led off{}, on{Pattern::kOn}, slow{Pattern::kSlow}, fast{Pattern::kFast}, alt{Pattern::kAlt},
    beat{Pattern::kBeat};

  const int err = error_code(in);
  if (err > 0) {
    static const char * kErr[] = {"", "E1 HC-SR04 sin datos", "E2 servos / PCA9685 no activos",
      "E3 locomocion no disponible", "E4 camara sin imagenes", "E5 robot_supervisor no corre (/diagnostics)",
      "E6 el robot se ha caido (calleja logs; calleja stop borra el aviso)"};
    static const char * kId[] = {"", "E1", "E2", "E3", "E4", "E5", "E6"};
    set(off, Led{Pattern::kCode, err}, off, kId[err], kErr[err]);
    return f;
  }

  if (!in.controller_state.empty()) {
    const auto s = state_name(in.controller_state);
    if (s == "FAILED") {
      set(off, on, Led{Pattern::kCode, failed_code(in.controller_state)}, "L19", in.controller_state);
    } else if (s == "DONE") {
      const int steps = done_steps(in.controller_state);
      set(on, off, steps > 0 ? Led{Pattern::kCode, steps} : off, "L18", in.controller_state);
    } else if (s == "STOPPED") {
      set(off, slow, off, "L09", in.controller_state);
    } else if (s == "WAIT_START") {
      set(fast, off, off, "L13", in.controller_state);
    } else if (s == "MEASURE") {
      set(slow, off, on, "L16", in.controller_state);
    } else if (s.rfind("CLIMB", 0) == 0) {
      set(fast, off, on, "L17", in.controller_state);
    } else if (is_turning(s)) {
      set(slow, off, alt, "L15", in.controller_state);
    } else {
      set(slow, off, off, "L14", in.controller_state);
    }
    return f;
  }

  // Pi on, robot stopped (calleja stop or never started): green off, blue says the network as in L04-L06.
  if (in.robot == Robot::kStopped) {
    if (in.building) {
      set(fast, off, fast, "L08", "Pi ocupada: compilando (calleja build log -f)");
    } else if (in.rescue_ap) {
      set(off, off, beat, "L20", "robot parado, Pi en la red de rescate Calleja-AP (ssh root@10.42.0.1)");
    } else if (in.wifi_connected && in.tailscale_connected) {
      set(off, off, on, "L10", "robot parado, Pi conectada (Wi-Fi + Tailscale)");
    } else if (in.wifi_connected) {
      set(off, off, slow, "L11", "robot parado, Wi-Fi sin Tailscale");
    } else {
      set(off, off, fast, "L12", "robot parado, Pi SIN CONEXION (sin Wi-Fi)");
    }
    return f;
  }

  if (err < 0) {
    set(off, off, slow, "L03", "arrancando: esperando al supervisor, el sensor, los servos y la locomocion");
    return f;
  }

  if (in.manual_motion) {
    set(slow, off, fast, "L07", "movimiento manual (/cmd_vel sin controller)");
  } else if (in.rescue_ap) {
    set(on, off, beat, "L21", "listo, Pi en la red de rescate Calleja-AP (ssh root@10.42.0.1)");
  } else if (in.wifi_connected && in.tailscale_connected) {
    set(on, off, on, "L04", "listo, conectado (Wi-Fi + Tailscale)");
  } else if (in.wifi_connected) {
    set(on, off, slow, "L05", "listo, Wi-Fi sin Tailscale");
  } else {
    set(on, off, fast, "L06", "listo, sin Wi-Fi");
  }
  return f;
}

}  // namespace stair_climber_leds

#endif  // STAIR_CLIMBER_LEDS__STATUS_LEDS_LOGIC_HPP_
