// Tests the detectors on synthetic images: a small ray tracer renders the floor, the stairs
// (rotated by a known angle) and a vertical tube, seen by the same pinhole camera model.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include "stair_climber_vision/camera_model.hpp"
#include "stair_climber_vision/obstacle_detector.hpp"
#include "stair_climber_vision/stair_detector.hpp"

using stair_climber_vision::CameraModel;
using stair_climber_vision::ObstacleDetector;
using stair_climber_vision::ObstacleParams;
using stair_climber_vision::StairDetector;

namespace
{

constexpr double kDeg = M_PI / 180.0;

struct Scene
{
  bool stairs = true;
  double stair_angle = 0.0;   // yaw of the stair normal [rad]
  double stair_dist = 0.25;   // distance from base_link origin to the first riser [m]
  double riser = 0.178;
  double tread = 0.28;
  int steps = 3;
  std::optional<cv::Point2d> tube;   // centre of a vertical tube
  double tube_radius = 0.02;
  double tube_height = 0.30;
  std::optional<cv::Point2d> mark;   // centre of a red disc painted on the floor
  double mark_radius = 0.04;
  // Stairs width: they span |lateral - stair_center| <= stair_half_width (lateral = along the
  // edges, + = left). Infinite by default.
  double stair_center = 0.0;
  double stair_half_width = std::numeric_limits<double>::infinity();
  cv::Vec3b floor_color{95, 105, 115}, riser_color{185, 185, 185}, tread_color{215, 215, 215};
  cv::Vec3b tube_color{30, 120, 230};
  // Hard shadow of the tube on the floor (directional light, as in Gazebo): floor points whose
  // path towards the light passes through the tube, up to shadow_length. Direction on the floor
  // from the tube towards the shadow.
  std::optional<cv::Point2d> shadow_dir;
  double shadow_length = 1.0;
  double shadow_factor = 0.35;
};

CameraModel makeCamera(double z, double pitch, int w = 320, int h = 240, double x = 0.0)
{
  CameraModel cam;
  cam.setIntrinsicsFromHfov(53.5 * kDeg, w, h);
  cam.setExtrinsics(CameraModel::opticalRotationFromRpy(0.0, pitch, 0.0), {x, 0.0, z});
  cam.setFloorZ(0.0);
  return cam;
}

cv::Mat render(const Scene & s, const CameraModel & cam, unsigned seed = 1)
{
  const cv::Vec3b floor = s.floor_color, riser = s.riser_color, tread = s.tread_color;
  const cv::Vec3b tube = s.tube_color, sky(235, 230, 225), mark(40, 40, 170);
  const cv::Vec3d C = cam.center();
  const double nx = std::cos(s.stair_angle), ny = std::sin(s.stair_angle);
  cv::Mat img(cam.height(), cam.width(), CV_8UC3);
  for (int v = 0; v < img.rows; ++v) {
    for (int u = 0; u < img.cols; ++u) {
      const cv::Vec3d r = cam.pixelToRay({double(u), double(v)});
      double best = std::numeric_limits<double>::infinity();
      cv::Vec3b col = sky;
      auto hit = [&](double t, const cv::Vec3b & c) {
          if (t > 1e-9 && t < best) {best = t; col = c;}
        };
      if (r[2] < 0) {
        const double t = -C[2] / r[2];
        const bool on_mark = s.mark &&
          std::hypot(C[0] + t * r[0] - s.mark->x, C[1] + t * r[1] - s.mark->y) < s.mark_radius;
        cv::Vec3b fc = on_mark ? mark : floor;
        if (s.tube && s.shadow_dir) {
          // Distance from the tube axis to the segment p -> p - L * dir (towards the light).
          const cv::Point2d p(C[0] + t * r[0], C[1] + t * r[1]);
          const cv::Point2d d = *s.shadow_dir * (1.0 / cv::norm(*s.shadow_dir));
          const double k = std::clamp(-(*s.tube - p).dot(d), 0.0, s.shadow_length);
          if (cv::norm(p - k * d - *s.tube) < s.tube_radius) {
            fc = cv::Vec3b(cv::saturate_cast<uint8_t>(fc[0] * s.shadow_factor),
                cv::saturate_cast<uint8_t>(fc[1] * s.shadow_factor),
                cv::saturate_cast<uint8_t>(fc[2] * s.shadow_factor));
          }
        }
        hit(t, fc);
      }
      if (s.stairs) {
        const double nr = nx * r[0] + ny * r[1];
        const double nc = nx * C[0] + ny * C[1];
        auto inside = [&](double t) {
            const double lat = -ny * (C[0] + t * r[0]) + nx * (C[1] + t * r[1]);
            return std::abs(lat - s.stair_center) <= s.stair_half_width;
          };
        for (int k = 0; k < s.steps; ++k) {
          const double dk = s.stair_dist + k * s.tread;
          if (nr > 1e-12) {
            const double t = (dk - nc) / nr;
            const double z = C[2] + t * r[2];
            if (z >= 0.0 && z <= (k + 1) * s.riser && inside(t)) {hit(t, riser);}
          }
          if (std::abs(r[2]) > 1e-12) {
            const double t = ((k + 1) * s.riser - C[2]) / r[2];
            const double along = nc + t * nr;
            const bool last = (k == s.steps - 1);
            if (along >= dk && (last || along <= dk + s.tread) && inside(t)) {hit(t, tread);}
          }
        }
      }
      if (s.tube) {
        const double ox = C[0] - s.tube->x, oy = C[1] - s.tube->y;
        const double a = r[0] * r[0] + r[1] * r[1];
        const double b = 2 * (ox * r[0] + oy * r[1]);
        const double c = ox * ox + oy * oy - s.tube_radius * s.tube_radius;
        const double disc = b * b - 4 * a * c;
        if (disc >= 0 && a > 0) {
          const double t = (-b - std::sqrt(disc)) / (2 * a);
          const double z = C[2] + t * r[2];
          if (z >= 0 && z <= s.tube_height) {hit(t, tube);}
        }
      }
      img.at<cv::Vec3b>(v, u) = col;
    }
  }
  cv::Mat noise(img.size(), CV_16SC3);
  cv::theRNG().state = seed;
  cv::randn(noise, 0, 3);
  cv::Mat out;
  img.convertTo(out, CV_16SC3);
  out += noise;
  out.convertTo(img, CV_8UC3);
  return img;
}

cv::Mat gray(const cv::Mat & bgr)
{
  cv::Mat g(bgr.size(), CV_8U);
  for (int v = 0; v < bgr.rows; ++v) {
    for (int u = 0; u < bgr.cols; ++u) {
      const auto & p = bgr.at<cv::Vec3b>(v, u);
      g.at<uint8_t>(v, u) = static_cast<uint8_t>((p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8);
    }
  }
  return g;
}

}  // namespace

class StairAngle : public ::testing::TestWithParam<double> {};

TEST_P(StairAngle, CameraAboveNosing)
{
  const auto cam = makeCamera(0.20, 15 * kDeg);
  Scene s;
  s.stair_angle = GetParam();
  s.stair_dist = 0.45;
  const auto r = StairDetector().detect(gray(render(s, cam)), cam);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, s.stair_angle, 1.5 * kDeg);
  ASSERT_TRUE(r.has_distance);
  EXPECT_NEAR(r.distance, s.stair_dist, 0.02);
}

TEST_P(StairAngle, CameraBelowNosing)
{
  // Lens lower than the first riser (0.178 m): the nosing is seen looking up.
  const auto cam = makeCamera(0.10, 10 * kDeg);
  Scene s;
  s.stair_angle = GetParam();
  const auto r = StairDetector().detect(gray(render(s, cam)), cam);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, s.stair_angle, 1.5 * kDeg);
  ASSERT_TRUE(r.has_distance);
  EXPECT_NEAR(r.distance, s.stair_dist, 0.02);
}

INSTANTIATE_TEST_SUITE_P(
  Angles, StairAngle,
  ::testing::Values(-30 * kDeg, -15 * kDeg, -5 * kDeg, 0.0, 8 * kDeg, 20 * kDeg, 30 * kDeg));

TEST(StairDetector, NothingOnEmptyFloor)
{
  const auto cam = makeCamera(0.12, 15 * kDeg);
  Scene s;
  s.stairs = false;
  EXPECT_FALSE(StairDetector().detect(gray(render(s, cam)), cam).detected);
}

struct TubeCase
{
  double x, y, stair_angle;
};

class TubeBearing : public ::testing::TestWithParam<TubeCase> {};

TEST_P(TubeBearing, FloorContrast)
{
  const auto cam = makeCamera(0.12, 15 * kDeg);
  Scene s;
  s.stair_angle = GetParam().stair_angle;
  s.stair_dist = 0.35;
  s.tube = cv::Point2d(GetParam().x, GetParam().y);
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  ASSERT_TRUE(st.detected);
  const auto r = ObstacleDetector().detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
  EXPECT_GT(r.angle_left, r.angle_right);
}

TEST_P(TubeBearing, Color)
{
  const auto cam = makeCamera(0.12, 15 * kDeg);
  Scene s;
  s.stair_angle = GetParam().stair_angle;
  s.stair_dist = 0.35;
  s.tube = cv::Point2d(GetParam().x, GetParam().y);
  ObstacleParams p;
  p.method = "color";
  const auto r = ObstacleDetector(p).detect(render(s, cam), cam, nullptr);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
}

INSTANTIATE_TEST_SUITE_P(
  Positions, TubeBearing,
  ::testing::Values(
    TubeCase{0.20, 0.0, 0.0}, TubeCase{0.18, 0.05, 0.1}, TubeCase{0.22, -0.06, -0.15},
    TubeCase{0.25, 0.08, 0.2}));

TEST(ObstacleDetector, StairsAreNotAnObstacle)
{
  const auto cam = makeCamera(0.12, 15 * kDeg);
  Scene s;
  s.stair_angle = 10 * kDeg;
  s.stair_dist = 0.30;
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  ASSERT_TRUE(st.detected);
  EXPECT_FALSE(ObstacleDetector().detect(img, cam, &st).detected);
}

TEST(ObstacleDetector, FloorMarkIsNotAnObstacle)
{
  // A red disc painted on the floor: different colour, but it does not rise above the horizon.
  const auto cam = makeCamera(0.12, 15 * kDeg);
  Scene s;
  s.stair_dist = 0.40;
  s.mark = cv::Point2d(0.25, 0.03);
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  EXPECT_FALSE(ObstacleDetector().detect(img, cam, &st).detected);
}

// Calleja crawling: lens 5 cm over the floor, looking 12.6 deg down, 4.2 cm ahead of base_link.
// Start of the test: first riser 0.258 m ahead of base_link, tube of 10 cm in between.
CameraModel robotCamera() {return makeCamera(0.0505, 0.219, 320, 240, 0.0424);}

class TubeFillsTheView : public ::testing::TestWithParam<double> {};

TEST_P(TubeFillsTheView, Bearing)
{
  const auto cam = robotCamera();
  Scene s;
  s.stair_dist = 0.258;
  s.tube = cv::Point2d(0.158, GetParam());
  s.tube_radius = 0.05;
  s.tube_height = 0.50;
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const auto r = ObstacleDetector().detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
}

// 0.06 and -0.05: one edge of the tube is out of the image.
INSTANTIATE_TEST_SUITE_P(
  Offsets, TubeFillsTheView, ::testing::Values(0.0, 0.02, -0.03, 0.06, -0.05));

TEST(ObstacleDetector, CloseTubeWithStairsInView)
{
  // The stairs are found, so the search area ends at their base and cuts most of the tube:
  // the edges must still come from the whole tube.
  const auto cam = robotCamera();
  Scene s;
  s.stair_dist = 0.32;
  s.stair_angle = 12 * kDeg;
  s.tube = cv::Point2d(0.17, 0.07);
  s.tube_radius = 0.05;
  s.tube_height = 0.50;
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const auto r = ObstacleDetector().detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
}

// Gazebo look (review 2026-12-16): light floor, dark stairs, robot square to the riser and the
// tube out of view. If the stairs are not found, the riser band was taken for the obstacle:
// it rises above the horizon and covers ~92 % of the width (the full-row filter needs 98 %).
struct RiserCase
{
  double yaw_deg, dist, center, half_width;
};

class RiserBase : public ::testing::TestWithParam<RiserCase> {};

Scene gazeboStairs(const RiserCase & c)
{
  Scene s;
  s.stair_angle = c.yaw_deg * kDeg;
  s.stair_dist = c.dist;
  s.stair_center = c.center;
  s.stair_half_width = c.half_width;
  s.floor_color = {190, 190, 190};
  s.riser_color = {75, 75, 75};
  s.tread_color = {80, 80, 80};
  return s;
}

TEST_P(RiserBase, IsNotAnObstacleWithoutStairs)
{
  const auto cam = robotCamera();
  const cv::Mat img = render(gazeboStairs(GetParam()), cam);
  const auto r = ObstacleDetector().detect(img, cam, nullptr);   // stairs not found
  EXPECT_FALSE(r.detected) << "obstacle at " << r.angle / kDeg << " deg";
}

INSTANTIATE_TEST_SUITE_P(
  Views, RiserBase,
  ::testing::Values(
    RiserCase{-6.0, 0.25, 0.50, 0.58}, RiserCase{0.0, 0.30, -0.50, 0.56},
    RiserCase{10.0, 0.35, 0.60, 0.65}, RiserCase{-15.0, 0.45, 0.0, 0.15}));

TEST(ObstacleDetector, TubeInFrontOfRiserWithoutStairs)
{
  // Same look with the tube between the robot and the riser: still found.
  const auto cam = robotCamera();
  Scene s = gazeboStairs({0.0, 0.40, 0.0, 1.0});
  s.tube = cv::Point2d(0.20, 0.03);
  s.tube_radius = 0.05;
  s.tube_height = 0.50;
  const auto r = ObstacleDetector().detect(render(s, cam), cam, nullptr);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
}

class TubeFromRobot : public ::testing::TestWithParam<cv::Point2d> {};

TEST_P(TubeFromRobot, NotTakenForARiser)
{
  // The straight-base test must keep the tube, close (curved base) or far (base almost straight
  // in the image, but short).
  const auto cam = robotCamera();
  Scene s;
  s.stairs = false;
  s.tube = GetParam();
  s.tube_radius = 0.05;
  s.tube_height = 0.50;
  const auto r = ObstacleDetector().detect(render(s, cam), cam, nullptr);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
}

INSTANTIATE_TEST_SUITE_P(
  Positions, TubeFromRobot,
  ::testing::Values(
    cv::Point2d(0.25, 0.0), cv::Point2d(0.35, -0.08), cv::Point2d(0.55, 0.05),
    cv::Point2d(0.45, -0.10)));

TEST(ObstacleDetector, CacheGivesTheSameResult)
{
  // Two postures on the same image: sharing the cache must not change either result.
  const auto down = robotCamera();
  const auto up = makeCamera(0.057, -0.197, 320, 240, 0.0424);
  Scene s = gazeboStairs({8.0, 0.40, 0.0, 1.0});
  s.tube = cv::Point2d(0.22, -0.04);
  s.tube_radius = 0.05;
  s.tube_height = 0.50;
  const cv::Mat img = render(s, down);
  const ObstacleDetector det;
  stair_climber_vision::ObstacleCache cache;
  const auto a = det.detect(img, down, nullptr, &cache);
  const auto b = det.detect(img, up, nullptr, &cache);
  const auto b0 = det.detect(img, up, nullptr);
  ASSERT_TRUE(a.detected);
  EXPECT_EQ(b.detected, b0.detected);
  EXPECT_DOUBLE_EQ(b.angle, b0.angle);
  EXPECT_EQ(cv::countNonZero(b.mask != b0.mask), 0);
}

// --- obstacle.method: vertical_edges ---

ObstacleParams verticalEdges()
{
  ObstacleParams p;
  p.method = "vertical_edges";
  return p;
}

Scene robotTube(double x, double y)
{
  Scene s;
  s.tube = cv::Point2d(x, y);
  s.tube_radius = 0.055;   // grey PVC tube of 11 cm
  s.tube_height = 0.50;
  return s;
}

class VerticalTube : public ::testing::TestWithParam<cv::Point2d> {};

TEST_P(VerticalTube, NoStairs)
{
  const auto cam = robotCamera();
  Scene s = robotTube(GetParam().x, GetParam().y);
  s.stairs = false;
  const auto r = ObstacleDetector(verticalEdges()).detect(render(s, cam), cam, nullptr);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
}

TEST_P(VerticalTube, StairsBehind)
{
  const auto cam = robotCamera();
  Scene s = gazeboStairs({5.0, 0.45, 0.0, 1.0});
  s.tube = cv::Point2d(GetParam().x * 0.8, GetParam().y);
  s.tube_radius = 0.055;
  s.tube_height = 0.50;
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const auto r = ObstacleDetector(verticalEdges()).detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  // 3 deg: at (0.32, 0.12) only one side is in view.
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 3.0 * kDeg);
}

INSTANTIATE_TEST_SUITE_P(
  Positions, VerticalTube,
  ::testing::Values(
    cv::Point2d(0.25, 0.0), cv::Point2d(0.35, -0.08), cv::Point2d(0.45, -0.10),
    cv::Point2d(0.40, 0.12)));

class VerticalTubeFillsTheView : public ::testing::TestWithParam<double> {};

TEST_P(VerticalTubeFillsTheView, Bearing)
{
  // Start of the test (as TubeFillsTheView): 0.06 and -0.05 leave one side out of the image.
  const auto cam = robotCamera();
  Scene s = robotTube(0.158, GetParam());
  s.stair_dist = 0.258;
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const auto r = ObstacleDetector(verticalEdges()).detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  // 3 deg: with the 11 cm tube this close, at most one side is in view (none when centred: then
  // the tube fills the image and the bearing is straight ahead).
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 3.0 * kDeg);
}

INSTANTIATE_TEST_SUITE_P(
  Offsets, VerticalTubeFillsTheView, ::testing::Values(0.0, 0.02, -0.03, 0.06, -0.05));

TEST(VerticalEdges, FloorOfTheSameColourAsTheTube)
{
  // Orange tube on an orange floor (the wood floor case): the colour gives nothing, the sides
  // of the tube against the stairs behind do.
  const auto cam = robotCamera();
  Scene s = gazeboStairs({0.0, 0.40, 0.0, 1.0});
  s.floor_color = s.tube_color;
  s.tube = cv::Point2d(0.24, -0.04);
  s.tube_radius = 0.055;
  s.tube_height = 0.50;
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const auto r = ObstacleDetector(verticalEdges()).detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  // Only one side in view and the base cannot be seen: the distance, and so the bearing, is only
  // bounded (README, "vertical_edges").
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 8.0 * kDeg);
  EXPECT_LT(r.angle, 0.0);
}

TEST(VerticalEdges, GreyTubeOnGreyFloor)
{
  // The real tube is grey PVC: almost no colour, and close in brightness to a grey floor. The
  // colour methods get little from it; its sides against the stairs behind still show.
  const auto cam = robotCamera();
  Scene s = gazeboStairs({-4.0, 0.42, 0.0, 1.0});
  s.floor_color = {150, 150, 150};
  s.riser_color = {200, 200, 200};
  s.tread_color = {205, 205, 205};
  s.tube_color = {125, 125, 125};
  s.tube = cv::Point2d(0.26, 0.05);
  s.tube_radius = 0.055;
  s.tube_height = 0.70;
  const cv::Mat img = render(s, cam);
  const auto r = ObstacleDetector(verticalEdges()).detect(img, cam, nullptr);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
  const auto f = ObstacleDetector().detect(img, cam, nullptr);
  std::cout << "[ floor_contrast, grey tube ] detected " << f.detected << ", error "
            << (f.angle - std::atan2(s.tube->y, s.tube->x)) / kDeg << " deg" << std::endl;
}

// The lab as described by the team (2026-12-16): grey PVC tube of 11 cm; light beige stairs and a
// floor of the same colour. Positions of the test: start (tube between the robot and the riser),
// off-centre, and after going round it.
// Estimated HSV ranges (OpenCV, H 0-179) for the lab: to be measured on real images.
ObstacleParams beigeBackgroundHsv()
{
  ObstacleParams p;
  p.method = "color";
  p.hsv_background = true;
  p.hsv_low = cv::Scalar(8, 25, 50);
  p.hsv_high = cv::Scalar(32, 140, 255);
  return p;
}

ObstacleParams greyTubeHsv()
{
  ObstacleParams p;
  p.method = "color";
  p.hsv_low = cv::Scalar(0, 0, 40);
  p.hsv_high = cv::Scalar(179, 30, 230);
  return p;
}

struct LabCase
{
  double tube_x, tube_y, stair_yaw_deg;
  double tolerance_deg;
};

class LabLook : public ::testing::TestWithParam<LabCase> {};

Scene labScene(const LabCase & c)
{
  Scene s;
  s.stair_angle = c.stair_yaw_deg * kDeg;
  s.stair_dist = 0.40;
  s.floor_color = {185, 212, 226};       // the floor is the colour of the stairs (team, 2026-12-16)
  s.riser_color = {175, 205, 220};       // light beige (BGR)
  s.tread_color = {185, 212, 226};
  s.tube_color = {128, 128, 128};        // grey PVC
  s.tube = cv::Point2d(c.tube_x, c.tube_y);
  s.tube_radius = 0.055;
  s.tube_height = 0.70;
  return s;
}

TEST_P(LabLook, VerticalEdges)
{
  const auto cam = robotCamera();
  const Scene s = labScene(GetParam());
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const auto r = ObstacleDetector(verticalEdges()).detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  const double truth = std::atan2(s.tube->y, s.tube->x);
  EXPECT_NEAR(r.angle, truth, GetParam().tolerance_deg * kDeg);
  if (std::abs(truth) > 2.0 * kDeg) {
    EXPECT_GT(r.angle * truth, 0.0) << "wrong side";
  }
  std::cout << "[ vertical_edges, lab look ] error " << (r.angle - truth) / kDeg << " deg"
            << std::endl;
  const auto f = ObstacleDetector().detect(img, cam, &st);
  std::cout << "[ floor_contrast, lab look ] detected " << f.detected << ", error "
            << (f.angle - std::atan2(s.tube->y, s.tube->x)) / kDeg << " deg" << std::endl;
  // floor_contrast with the floor colour given instead of sampled at the bottom of the image.
  ObstacleParams fixed;
  cv::Mat px(1, 1, CV_8UC3, cv::Scalar(s.floor_color[0], s.floor_color[1], s.floor_color[2])), lab;
  cv::cvtColor(px, lab, cv::COLOR_BGR2Lab);
  const auto l = lab.at<cv::Vec3b>(0, 0);
  fixed.floor_lab = {double(l[0]), double(l[1]), double(l[2])};
  const auto ff = ObstacleDetector(fixed).detect(img, cam, &st);
  std::cout << "[ floor_contrast (floor_lab given), lab look ] detected " << ff.detected
            << ", error " << (ff.angle - truth) / kDeg << " deg" << std::endl;
  const auto g = ObstacleDetector(greyTubeHsv()).detect(img, cam, &st);
  std::cout << "[ color (grey tube range), lab look ] detected " << g.detected << ", error "
            << (g.angle - truth) / kDeg << " deg" << std::endl;
}

TEST_P(LabLook, ColorWithBeigeBackground)
{
  const auto cam = robotCamera();
  const Scene s = labScene(GetParam());
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const auto r = ObstacleDetector(beigeBackgroundHsv()).detect(img, cam, &st);
  ASSERT_TRUE(r.detected);
  const double truth = std::atan2(s.tube->y, s.tube->x);
  std::cout << "[ color (beige background), lab look ] error " << (r.angle - truth) / kDeg
            << " deg" << std::endl;
  EXPECT_NEAR(r.angle, truth, 2.0 * kDeg);
}

// Hard shadow of the tube on the beige floor (Gazebo's directional light; much softer in the lab).
TEST(LabLook, HardShadow)
{
  const auto cam = robotCamera();
  Scene s = labScene({0.29, 0.0, 0.0, 2.0});
  s.shadow_dir = cv::Point2d(-0.6, 1.0);
  const cv::Mat img = render(s, cam);
  const auto st = StairDetector().detect(gray(img), cam);
  const double truth = std::atan2(s.tube->y, s.tube->x);
  const auto v = ObstacleDetector(verticalEdges()).detect(img, cam, &st);
  ASSERT_TRUE(v.detected);
  EXPECT_NEAR(v.angle, truth, 1.0 * kDeg);
  const auto c = ObstacleDetector(beigeBackgroundHsv()).detect(img, cam, &st);
  ASSERT_TRUE(c.detected);
  EXPECT_NEAR(c.angle, truth, 2.0 * kDeg);
  const auto f = ObstacleDetector().detect(img, cam, &st);
  std::cout << "[ shadow on beige ] color (beige background) error " << (c.angle - truth) / kDeg
            << " deg; floor_contrast detected " << f.detected << ", error "
            << (f.angle - truth) / kDeg << " deg" << std::endl;
}

INSTANTIATE_TEST_SUITE_P(
  Positions, LabLook,
  ::testing::Values(
    // Start: the tube fills the view / one side in view.
    LabCase{0.16, 0.0, 0.0, 2.0}, LabCase{0.16, 0.03, 0.0, 1.0},
    // One side in view; its base, a circle of the known radius, gives the distance.
    LabCase{0.20, -0.06, 8.0, 1.0}, LabCase{0.26, 0.08, -10.0, 1.0},
    LabCase{0.30, -0.12, 5.0, 1.0},
    // Both sides in view.
    LabCase{0.30, 0.0, 0.0, 2.0}, LabCase{0.34, 0.05, 6.0, 2.0}));


// Floor and stairs of the same colour: the edges of the stairs are only in the shading of the
// faces. Riser 10 % darker than the floor and the treads (ESTIMADO: depends on the lights).
class LabStairs : public ::testing::TestWithParam<double> {};

TEST_P(LabStairs, SameColourAsTheFloor)
{
  const auto cam = robotCamera();
  Scene s = labScene({0.0, 0.0, GetParam(), 2.0});
  s.tube.reset();
  s.stair_dist = 0.30;
  for (int c = 0; c < 3; ++c) {
    s.riser_color[c] = cv::saturate_cast<uchar>(0.9 * s.floor_color[c]);
  }
  const auto r = StairDetector().detect(gray(render(s, cam)), cam);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, s.stair_angle, 2.0 * kDeg);
}

INSTANTIATE_TEST_SUITE_P(Angles, LabStairs, ::testing::Values(-10.0, 0.0, 8.0));

// Justo's shadow case (review 2026-12-16): tube centred, hard shadow towards the robot's left.
Scene shadowScene()
{
  Scene s = gazeboStairs({0.0, 0.45, 0.0, 1.0});
  s.tube = cv::Point2d(0.29, 0.0);
  s.tube_radius = 0.055;
  s.tube_height = 0.50;
  s.shadow_dir = cv::Point2d(-0.6, 1.0);
  return s;
}

TEST(VerticalEdges, ShadowDoesNotMoveTheBearing)
{
  const auto cam = robotCamera();
  const Scene s = shadowScene();
  const auto r = ObstacleDetector(verticalEdges()).detect(render(s, cam), cam, nullptr);
  ASSERT_TRUE(r.detected);
  EXPECT_NEAR(r.angle, std::atan2(s.tube->y, s.tube->x), 2.0 * kDeg);
}

TEST(FloorContrast, ShadowCase)
{
  // Not fixed on purpose (Gazebo's hard shadow; the lab light is diffuse): only records what
  // floor_contrast gives, for the README.
  const auto cam = robotCamera();
  const Scene s = shadowScene();
  const auto r = ObstacleDetector().detect(render(s, cam), cam, nullptr);
  RecordProperty("detected", r.detected);
  std::cout << "[ floor_contrast with shadow ] detected " << r.detected << ", error "
            << (r.angle - std::atan2(s.tube->y, s.tube->x)) / kDeg << " deg" << std::endl;
}

TEST_P(RiserBase, VerticalEdgesNoObstacle)
{
  const auto cam = robotCamera();
  const cv::Mat img = render(gazeboStairs(GetParam()), cam);
  const auto r = ObstacleDetector(verticalEdges()).detect(img, cam, nullptr);
  EXPECT_FALSE(r.detected) << "obstacle at " << r.angle / kDeg << " deg";
}

TEST(VerticalEdges, NothingOnEmptyFloorOrMarks)
{
  const auto cam = robotCamera();
  Scene s;
  s.stairs = false;
  s.mark = cv::Point2d(0.25, 0.03);
  EXPECT_FALSE(ObstacleDetector(verticalEdges()).detect(render(s, cam), cam, nullptr).detected);
}

TEST(VerticalEdges, TwoPosturesShareTheCache)
{
  const auto down = robotCamera();
  const auto up = makeCamera(0.057, -0.197, 320, 240, 0.0424);
  const cv::Mat img = render(shadowScene(), down);
  const ObstacleDetector det(verticalEdges());
  stair_climber_vision::ObstacleCache cache;
  det.detect(img, down, nullptr, &cache);
  const auto b = det.detect(img, up, nullptr, &cache);
  const auto b0 = det.detect(img, up, nullptr);
  EXPECT_EQ(b.detected, b0.detected);
  EXPECT_DOUBLE_EQ(b.angle, b0.angle);
}

TEST(StairDetector, SpreadGrowsWithWrongPitch)
{
  // Stairs seen from the robot at 20 deg, nose up: with the nose-down pitch the edges fan out.
  const auto right = makeCamera(0.0505, -0.197, 320, 240, 0.0424);
  const auto wrong = makeCamera(0.0505, 0.219, 320, 240, 0.0424);
  Scene s;
  s.stair_dist = 0.30;
  s.stair_angle = 20 * kDeg;
  const cv::Mat g = gray(render(s, right));
  const StairDetector det;
  const auto segs = det.extractSegments(g);
  const auto a = det.fromSegments(segs, right, g.cols);
  const auto b = det.fromSegments(segs, wrong, g.cols);
  ASSERT_TRUE(a.detected);
  EXPECT_NEAR(a.angle, s.stair_angle, 2.0 * kDeg);
  EXPECT_LT(a.spread, 2.0 * kDeg);
  EXPECT_GT(b.spread, 3.0 * a.spread);
  // Same result as detect().
  const auto d = det.detect(g, right);
  EXPECT_DOUBLE_EQ(d.angle, a.angle);
}

class StairsFromRobotCamera : public ::testing::TestWithParam<double> {};

TEST_P(StairsFromRobotCamera, Angle)
{
  // Only the base of the first riser is in view (the nosing is above the image).
  const auto cam = robotCamera();
  Scene s;
  s.stair_dist = 0.30;
  s.stair_angle = GetParam() * kDeg;
  const auto r = StairDetector().detect(gray(render(s, cam)), cam);
  ASSERT_TRUE(r.detected);
  // 2 deg: the base line is seen only 9 deg below the horizon, so its direction is less exact.
  EXPECT_NEAR(r.angle, s.stair_angle, 2.0 * kDeg);
}

INSTANTIATE_TEST_SUITE_P(Angles, StairsFromRobotCamera, ::testing::Values(-25.0, -10.0, 0.0, 15.0));

TEST(CameraModel, ProjectRoundTrip)
{
  const auto cam = makeCamera(0.15, 20 * kDeg);
  cv::Point2d px, xy;
  ASSERT_TRUE(cam.project({0.4, 0.1, 0.0}, px));
  ASSERT_TRUE(cam.pixelToFloor(px, xy));
  EXPECT_NEAR(xy.x, 0.4, 1e-9);
  EXPECT_NEAR(xy.y, 0.1, 1e-9);
  // A point to the left (y > 0) appears in the left half of the image.
  EXPECT_LT(px.x, cam.width() / 2.0);
}
