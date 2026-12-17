// Stair climb of Calleja split into phases with a few physical parameters each (the "recipe" of the climb_178
// emote). Plain C++: used by the climb_tuner node and by its test, which checks that the default recipe rebuilds
// the climb_178 emote point by point.
//
// Units: mm and s. Each foot keyframe is (x, dy, z) relative to the hip (coxa) axis of its leg, with dy = extra
// coxa opening over the foot with the coxa closed (y = ref_y + dy on the left, ref_y - dy on the right). Both legs
// do the same; in the phases where they move one after the other, the keyframes carry each leg separately.
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace stair_climber_locomotion
{

struct Foot
{
  double x{0.0}, dy{0.0}, z{0.0};
};

struct Keyframe
{
  double t{0.0};  // s from the start of the phase (or of the whole climb)
  Foot left, right;
};

// One sample of the emote: time and the 6 foot coordinates [xl, yl, zl, xr, yr, zr] in mm.
struct EmotePoint
{
  double t{0.0};
  std::vector<double> positions;
};

struct ParamSpec
{
  std::string name;       // without the phase prefix
  std::vector<double> def;  // one value = scalar; several = list (its length can change, within min_len..max_len)
  double min, max;        // for every value of the list
  std::string unit, help;
  bool integer{false};
  size_t min_len{1}, max_len{1};
  bool is_list() const {return max_len > 1 || min_len != 1;}
};

struct PhaseSpec
{
  std::string name, title, help;
  std::vector<ParamSpec> params;
};

class ClimbRecipe
{
public:
  ClimbRecipe();

  static const std::vector<PhaseSpec> & phases();
  static const std::vector<ParamSpec> & common();  // "comun.*": standby and reference of the feet

  // Values by full name ("aproximacion.ciclos", "comun.standby_z"...). set() checks the range and returns an
  // error message, or "" if it was accepted.
  std::string set(const std::string & full_name, const std::vector<double> & value);
  const std::vector<double> & get(const std::string & full_name) const;
  double scalar(const std::string & full_name) const {return get(full_name).front();}

  // Keyframes edited by hand: they replace the generated keyframe `index` (>= 1) of a phase while the phase keeps
  // at least index + 1 keyframes. The time is relative to the start of the phase.
  void set_override(size_t phase, size_t index, const Keyframe & kf) {overrides_[{phase, index}] = kf;}
  void clear_override(size_t phase, size_t index) {overrides_.erase({phase, index});}
  void clear_overrides(size_t phase);
  const std::map<std::pair<size_t, size_t>, Keyframe> & overrides() const {return overrides_;}

  Foot standby() const;
  // Keyframes of phase k from its start pose: the first one is (0, start). Overrides applied.
  std::vector<Keyframe> phase_keyframes(size_t k) const;
  // Keyframes generated for phase k, without the overrides.
  std::vector<Keyframe> generated_keyframes(size_t k) const;
  Keyframe phase_start(size_t k) const;  // end pose of phase k - 1 (standby for the first)
  // Phases first..last (inclusive) one after the other, from the start of `first`, times from 0.
  std::vector<Keyframe> sequence(size_t first, size_t last) const;

  // Linear interpolation in Cartesian every dt (as the climb_178 generator): one point per dt after the first
  // keyframe, positions rounded to 0.01 mm and times to 0.01 s.
  std::vector<EmotePoint> densify(const std::vector<Keyframe> & kf, double dt) const;

private:
  std::vector<Keyframe> build(size_t k, const Keyframe & start) const;
  std::map<std::string, std::vector<double>> values_;
  std::map<std::pair<size_t, size_t>, Keyframe> overrides_;
};

// Recipe as a ROS 2 parameters YAML (the file climb_tuner loads): comun.*, fase.<fase>.*, editados.<fase>.
// `header` is written as comment lines at the top.
std::string recipe_to_yaml(const ClimbRecipe & r, const std::string & header);

// Text of an emotes file with the emote `name` (points `pts`) replaced, or appended at the end if it is not there
// yet. The block written by this function starts with the line "  # [climb_tuner] <name>" (and `comment` as more
// comment lines); only blocks with that marker are replaced, so hand-written emotes are never touched.
std::string replace_emote(const std::string & emotes_text, const std::string & name,
  const std::vector<EmotePoint> & pts, const std::string & comment);

}  // namespace stair_climber_locomotion
