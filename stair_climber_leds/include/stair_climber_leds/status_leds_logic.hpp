// Pure logic of the status LEDs of Calleja (no ROS, no GPIO), so that it can be unit tested.
// It implements the table of the README ("Nodo status_leds"):
//   green = all good / running, red = error or stop, blue = extra info (network, activity, steps, reason code).
#ifndef STAIR_CLIMBER_LEDS__STATUS_LEDS_LOGIC_HPP_
#define STAIR_CLIMBER_LEDS__STATUS_LEDS_LOGIC_HPP_

#include <cctype>
#include <cmath>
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
};

struct Led
{
  Pattern pattern{Pattern::kOff};
  int n{0};  // only for kCode
};

struct Frame
{
  Led green, red, blue;
  int warning{0};      // 1-3: red flashes overlaid every 2 s (section F of the table)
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

// "STATE: reason" -> "STATE"
inline std::string state_name(const std::string & msg)
{
  const auto p = msg.find(':');
  std::string s = msg.substr(0, p);
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {s.pop_back();}
  return s;
}

// First whole number in the text (number of steps in the DONE messages), or 0.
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

// Reason of a FAILED message of stairclimber_vision / stairclimber_simple -> blue code 1-7.
inline int failed_code(const std::string & msg)
{
  auto has = [&msg](const char * s) {return msg.find(s) != std::string::npos;};
  if (has("no obstacle found") || has("could not back off")) {return 1;}
  if (has("cannot go around") || has("in the way while going to the side")) {return 2;}
  if (has("still too close to the obstacle") || has("still in front of the obstacle")) {return 3;}
  if (has("riser not reached") || has("no riser in front")) {return 4;}
  if (has("emote")) {return 5;}
  if (has("onto the tread")) {return 6;}
  return 7;
}

inline bool is_turning(const std::string & s)
{
  return s == "TURN_AWAY" || s == "FACE_STAIRS" || s == "CORRECT" || s.rfind("ALIGN_", 0) == 0 ||
         s == "AVOID_TURN_AWAY" || s == "AVOID_FACE_STAIRS" || s == "AVOID_LOOK" || s == "AVOID_LOOK_BACK";
}

struct StatusInputs
{
  double t{0.0};                 // s since the node started
  bool startup{true};            // not every check OK yet and t < startup_timeout
  // What has to be there (parameters).
  bool need_sonar{true}, need_servos{true}, need_locomotion{true}, need_vision{true};
  // Checks (section E).
  bool sonar_ok{false}, servos_ok{false}, locomotion_ok{false}, camera_ok{false}, vision_ok{false};
  // Manager: last "STATE: reason" of a manager that is still publishing (empty = none).
  std::string manager_state;
  // Idle (section B).
  bool wifi_up{false}, tailscale_up{false}, manual_motion{false};
  // Warnings (section F).
  bool undervoltage{false}, hot{false};
};

inline bool manager_running(const StatusInputs & in)
{
  if (in.manager_state.empty()) {return false;}
  const auto s = state_name(in.manager_state);
  return s != "DONE" && s != "FAILED";
}

// The error code of section E (1-4), or 0 if all the required parts are OK.
// The camera is only an error before the run: during it the manager goes on with the sonar (warning 3).
// The vision node is not checked before the run: it is started together with the manager.
inline int error_code(const StatusInputs & in)
{
  if (in.need_sonar && !in.sonar_ok) {return 1;}
  if (in.need_servos && !in.servos_ok) {return 2;}
  if (in.need_locomotion && !in.locomotion_ok) {return 3;}
  if (in.need_vision && !manager_running(in) && !in.camera_ok) {return 4;}
  return 0;
}

inline int warning_code(const StatusInputs & in)
{
  if (in.undervoltage) {return 1;}
  if (in.hot) {return 2;}
  if (in.need_vision && manager_running(in) && !(in.camera_ok && in.vision_ok)) {return 3;}
  return 0;
}

inline Frame decide(const StatusInputs & in)
{
  Frame f;
  f.warning = warning_code(in);
  auto set = [&f](Led g, Led r, Led b, const char * id, const std::string & what) {
      f.green = g; f.red = r; f.blue = b; f.id = id; f.what = what;
    };
  const Led off{}, on{Pattern::kOn}, slow{Pattern::kSlow}, fast{Pattern::kFast}, alt{Pattern::kAlt};

  const int err = error_code(in);
  if (err != 0) {
    if (in.startup) {
      set(off, off, slow, "L03", "arrancando: esperando al sensor, los servos y la locomocion");
      return f;
    }
    static const char * kErr[] = {"", "E1 HC-SR04 sin datos", "E2 servos / PCA9685 no activos",
      "E3 locomocion no disponible", "E4 camara sin imagenes"};
    static const char * kId[] = {"", "E1", "E2", "E3", "E4"};
    set(off, Led{Pattern::kCode, err}, off, kId[err], kErr[err]);
    return f;
  }

  if (!in.manager_state.empty()) {
    const auto s = state_name(in.manager_state);
    if (s == "FAILED") {
      set(off, on, Led{Pattern::kCode, failed_code(in.manager_state)}, "L19", in.manager_state);
    } else if (s == "DONE") {
      const int steps = first_number(in.manager_state);
      set(on, off, steps > 0 ? Led{Pattern::kCode, steps} : off, "L18", in.manager_state);
    } else if (s == "WAIT_START") {
      set(fast, off, off, "L13", in.manager_state);
    } else if (s == "MEASURE") {
      set(slow, off, on, "L16", in.manager_state);
    } else if (s == "CLIMB" || s == "CLIMB_WAIT") {
      set(fast, off, on, "L17", in.manager_state);
    } else if (is_turning(s)) {
      set(slow, off, alt, "L15", in.manager_state);
    } else {
      set(slow, off, off, "L14", in.manager_state);
    }
    return f;
  }

  if (in.manual_motion) {
    set(slow, off, fast, "L07", "movimiento manual (/cmd_vel sin autonomia)");
  } else if (in.wifi_up && in.tailscale_up) {
    set(on, off, on, "L04", "listo, conectado (Wi-Fi + Tailscale)");
  } else if (in.wifi_up) {
    set(on, off, slow, "L05", "listo, Wi-Fi sin Tailscale");
  } else {
    set(on, off, fast, "L06", "listo, sin Wi-Fi");
  }
  return f;
}

}  // namespace stair_climber_leds

#endif  // STAIR_CLIMBER_LEDS__STATUS_LEDS_LOGIC_HPP_
