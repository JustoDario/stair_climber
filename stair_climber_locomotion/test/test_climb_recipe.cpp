// The default recipe must rebuild the climb_178 emote of config/stair_climber_emotes.yaml (the one validated in
// Gazebo): same number of points, same times and the same foot positions (the YAML keeps 0.1 mm).
#include <gtest/gtest.h>
#include <yaml-cpp/yaml.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "stair_climber_locomotion/climb_recipe.hpp"

using stair_climber_locomotion::ClimbRecipe;

// The emote YAML keeps 1 decimal (the generator wrote round(v, 1) of its 2-decimal points).
static double round1(double v)
{
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.1f", v);
  return std::strtod(buf, nullptr);
}

TEST(ClimbRecipe, DefaultsRebuildClimb178)
{
  const YAML::Node pts = YAML::LoadFile(std::string(EMOTES_FILE))["emotes"]["climb_178"]["points"];
  ASSERT_TRUE(pts && pts.IsSequence());
  ClimbRecipe r;
  const auto out = r.densify(r.sequence(0, ClimbRecipe::phases().size() - 1), r.scalar("comun.dt"));
  ASSERT_EQ(out.size(), pts.size());
  for (size_t i = 0; i < out.size(); ++i) {
    EXPECT_NEAR(out[i].t, pts[i]["time_s"].as<double>(), 1e-9) << "point " << i;
    const auto p = pts[i]["positions_mm"].as<std::vector<double>>();
    ASSERT_EQ(p.size(), 6u);
    for (size_t k = 0; k < 6; ++k) {
      EXPECT_NEAR(round1(out[i].positions[k]), p[k], 1e-9) << "point " << i << " (t " << out[i].t << ") coordinate " << k;
    }
  }
}

TEST(ClimbRecipe, PhasesChainAndOverrides)
{
  ClimbRecipe r;
  const size_t n = ClimbRecipe::phases().size();
  for (size_t k = 1; k < n; ++k) {
    const auto prev = r.phase_keyframes(k - 1).back(), start = r.phase_keyframes(k).front();
    EXPECT_DOUBLE_EQ(prev.left.z, start.left.z);
    EXPECT_DOUBLE_EQ(prev.right.x, start.right.x);
  }
  // An edited keyframe replaces the generated one, and the next phase starts where the edited phase ends.
  auto last = r.phase_keyframes(3).back();
  last.left.z -= 5.0;
  last.right.z -= 5.0;
  r.set_override(3, r.phase_keyframes(3).size() - 1, last);
  EXPECT_DOUBLE_EQ(r.phase_start(4).left.z, last.left.z);
  r.clear_overrides(3);
  EXPECT_DOUBLE_EQ(r.phase_start(4).left.z, last.left.z + 5.0);
}

TEST(ClimbRecipe, RejectsOutOfRange)
{
  ClimbRecipe r;
  EXPECT_FALSE(r.set("aproximacion.ciclos", {2.5}).empty());
  EXPECT_FALSE(r.set("empuje_fondo.z_fondo", {-400}).empty());
  EXPECT_FALSE(r.set("no.existe", {1}).empty());
  EXPECT_TRUE(r.set("aproximacion.ciclos", {6}).empty());
  EXPECT_EQ(r.scalar("aproximacion.ciclos"), 6);
}

TEST(ClimbRecipe, YamlAndEmoteWriters)
{
  ClimbRecipe r;
  ASSERT_EQ(r.set("repisar.empujes", {2}), "");
  r.set_override(2, 1, stair_climber_locomotion::Keyframe{1.5, {-50, 60, -62}, {-50, 60, -62}});
  const auto yaml = stair_climber_locomotion::recipe_to_yaml(r, "cabecera");
  EXPECT_NE(yaml.find("# cabecera\n/**:\n  ros__parameters:\n"), std::string::npos);
  EXPECT_NE(yaml.find("        empujes: 2.0\n"), std::string::npos);
  EXPECT_NE(yaml.find("      empuje_cadera: [1.0, 1.5, -50.0, 60.0, -62.0, -50.0, 60.0, -62.0]\n"), std::string::npos);
  const auto loaded = YAML::Load(yaml)["/**"]["ros__parameters"];
  EXPECT_EQ(loaded["fase"]["aproximacion"].size(), ClimbRecipe::phases()[0].params.size());

  // Appended once, then replaced in place; other emotes untouched.
  const std::string base = "emotes:\n  a:\n    points:\n    - time_s: 0.0\n      positions_mm: [1]\n";
  const std::vector<stair_climber_locomotion::EmotePoint> p1{{0.0, {1, 2, 3, 4, 5, 6}}};
  const std::vector<stair_climber_locomotion::EmotePoint> p2{{0.0, {1, 2, 3, 4, 5, 6}}, {0.1, {1, 2, 3, 4, 5, 7}}};
  const auto once = stair_climber_locomotion::replace_emote(base, "x", p1, "uno");
  const auto twice = stair_climber_locomotion::replace_emote(once + "  b:\n    points: []\n", "x", p2, "dos");
  const auto e = YAML::Load(twice)["emotes"];
  EXPECT_EQ(e["a"]["points"].size(), 1u);
  EXPECT_EQ(e["x"]["points"].size(), 2u);
  EXPECT_TRUE(e["b"]);
  EXPECT_EQ(twice.find("# uno"), std::string::npos);
}
