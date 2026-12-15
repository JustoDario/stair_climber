// Tests the detectors on synthetic images: a small ray tracer renders the floor, the stairs
// (rotated by a known angle) and a vertical tube, seen by the same pinhole camera model.

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <optional>
#include <vector>

#include <opencv2/core.hpp>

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
  const cv::Vec3b floor(95, 105, 115), riser(185, 185, 185), tread(215, 215, 215);
  const cv::Vec3b tube(30, 120, 230), sky(235, 230, 225), mark(40, 40, 170);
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
        hit(t, on_mark ? mark : floor);
      }
      if (s.stairs) {
        const double nr = nx * r[0] + ny * r[1];
        const double nc = nx * C[0] + ny * C[1];
        for (int k = 0; k < s.steps; ++k) {
          const double dk = s.stair_dist + k * s.tread;
          if (nr > 1e-12) {
            const double t = (dk - nc) / nr;
            const double z = C[2] + t * r[2];
            if (z >= 0.0 && z <= (k + 1) * s.riser) {hit(t, riser);}
          }
          if (std::abs(r[2]) > 1e-12) {
            const double t = ((k + 1) * s.riser - C[2]) / r[2];
            const double along = nc + t * nr;
            const bool last = (k == s.steps - 1);
            if (along >= dk && (last || along <= dk + s.tread)) {hit(t, tread);}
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
