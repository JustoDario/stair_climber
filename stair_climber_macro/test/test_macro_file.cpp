#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

#include "stair_climber_macro/macro_file.hpp"

using stair_climber_macro::Macro;
using stair_climber_macro::Segment;

namespace
{
std::string tmp_path(const std::string & name) {return std::string("/tmp/test_macro_") + name + ".yaml";}
}

TEST(MacroFile, RoundTrip)
{
  Macro m;
  m.name = "prueba";
  m.recorded = "2026-12-18 18:40:12";
  Segment a;
  a.type = "avanzar"; a.duration_s = 3.1; a.vx = 0.5; a.sonar_start = 0.352; a.sonar_end = std::nan("");
  Segment b;
  b.type = "emote"; b.emote = "climb_178_real"; b.duration_s = 85.3; b.result = "ok";
  Segment c;
  c.type = "girar_der"; c.duration_s = 1.25; c.wz = -1.0; c.sonar_start = 0.2; c.sonar_end = 0.21;
  m.segments = {a, b, c};
  const auto path = tmp_path("roundtrip");
  stair_climber_macro::save_macro(m, path);
  const Macro r = stair_climber_macro::load_macro(path);
  std::remove(path.c_str());
  ASSERT_EQ(r.segments.size(), 3u);
  EXPECT_EQ(r.name, "prueba");
  EXPECT_EQ(r.recorded, "2026-12-18 18:40:12");
  EXPECT_EQ(r.segments[0].type, "avanzar");
  EXPECT_NEAR(r.segments[0].duration_s, 3.1, 1e-9);
  EXPECT_NEAR(r.segments[0].vx, 0.5, 1e-9);
  EXPECT_TRUE(std::isnan(r.segments[0].sonar_end));
  EXPECT_EQ(r.segments[1].emote, "climb_178_real");
  EXPECT_EQ(r.segments[1].result, "ok");
  EXPECT_NEAR(r.segments[2].wz, -1.0, 1e-9);
}

TEST(MacroFile, RejectsBadFiles)
{
  const auto path = tmp_path("bad");
  {
    std::ofstream f(path);
    f << "nombre: x\ntramos:\n  - {tipo: volar, duracion_s: 1}\n";
  }
  EXPECT_THROW(stair_climber_macro::load_macro(path), std::runtime_error);
  {
    std::ofstream f(path);
    f << "nombre: x\ntramos: []\n";
  }
  EXPECT_THROW(stair_climber_macro::load_macro(path), std::runtime_error);
  {
    std::ofstream f(path);
    f << "nombre: x\ntramos:\n  - {tipo: emote, duracion_s: 2}\n";
  }
  EXPECT_THROW(stair_climber_macro::load_macro(path), std::runtime_error);
  std::remove(path.c_str());
  EXPECT_THROW(stair_climber_macro::load_macro(tmp_path("does_not_exist")), std::runtime_error);
}

TEST(MacroFile, HandEditedFile)
{
  const auto path = tmp_path("hand");
  {
    std::ofstream f(path);
    f << "nombre: mano\ntramos:\n  - {tipo: avanzar, duracion_s: 2, vx: 0.5}\n"
         "  - {tipo: emote, nombre: climb_178_real, duracion_s: 85}\n";
  }
  const Macro r = stair_climber_macro::load_macro(path);
  std::remove(path.c_str());
  ASSERT_EQ(r.segments.size(), 2u);
  EXPECT_EQ(r.segments[1].result, "ok");   // missing resultado = ok
  EXPECT_TRUE(stair_climber_macro::is_motion("pausa"));
  EXPECT_FALSE(stair_climber_macro::is_motion("emote"));
}
