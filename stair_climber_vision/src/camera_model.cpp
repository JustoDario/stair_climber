// Pinhole camera model placed in base_link (see camera_model.hpp).
#include "stair_climber_vision/camera_model.hpp"

#include <cmath>
#include <limits>
#include <vector>

#include <opencv2/calib3d.hpp>

namespace stair_climber_vision
{

namespace
{
constexpr double kMinRayZ = 1e-6;
}

double wrapAngle(double a)
{
  a = std::fmod(a + M_PI, 2.0 * M_PI);
  if (a <= 0.0) {
    a += 2.0 * M_PI;
  }
  return a - M_PI;
}

void CameraModel::setIntrinsics(const cv::Matx33d & K, const cv::Mat & dist, int width, int height)
{
  K_ = K;
  dist_ = dist.empty() ? cv::Mat() : dist.clone();
  has_distortion_ = !dist_.empty() && cv::countNonZero(dist_ != 0.0) > 0;
  width_ = width;
  height_ = height;
  maps_valid_ = false;
}

void CameraModel::setIntrinsicsFromHfov(double hfov, int width, int height)
{
  const double f = 0.5 * width / std::tan(0.5 * hfov);
  setIntrinsics(
    cv::Matx33d(f, 0, 0.5 * (width - 1), 0, f, 0.5 * (height - 1), 0, 0, 1), cv::Mat(),
    width, height);
}

void CameraModel::setExtrinsics(const cv::Matx33d & R_base_optical, const cv::Vec3d & center)
{
  R_ = R_base_optical;
  center_ = center;
  maps_valid_ = false;
}

CameraModel CameraModel::scaled(double s) const
{
  CameraModel m = *this;
  m.K_(0, 0) *= s;
  m.K_(1, 1) *= s;
  m.K_(0, 2) = (K_(0, 2) + 0.5) * s - 0.5;
  m.K_(1, 2) = (K_(1, 2) + 0.5) * s - 0.5;
  m.width_ = static_cast<int>(std::lround(width_ * s));
  m.height_ = static_cast<int>(std::lround(height_ * s));
  m.maps_valid_ = false;
  return m;
}

cv::Matx33d CameraModel::linkFromOptical()
{
  // Columns: optical x (right) = -y_link, optical y (down) = -z_link, optical z (fwd) = x_link.
  return cv::Matx33d(
    0, 0, 1,
    -1, 0, 0,
    0, -1, 0);
}

cv::Matx33d CameraModel::opticalRotationFromRpy(double roll, double pitch, double yaw)
{
  const double cr = std::cos(roll), sr = std::sin(roll);
  const double cp = std::cos(pitch), sp = std::sin(pitch);
  const double cy = std::cos(yaw), sy = std::sin(yaw);
  const cv::Matx33d Rz(cy, -sy, 0, sy, cy, 0, 0, 0, 1);
  const cv::Matx33d Ry(cp, 0, sp, 0, 1, 0, -sp, 0, cp);
  const cv::Matx33d Rx(1, 0, 0, 0, cr, -sr, 0, sr, cr);
  return Rz * Ry * Rx * linkFromOptical();
}

cv::Point2d CameraModel::normalize(const cv::Point2d & px) const
{
  if (!has_distortion_) {
    return {(px.x - K_(0, 2)) / K_(0, 0), (px.y - K_(1, 2)) / K_(1, 1)};
  }
  std::vector<cv::Point2d> in{px}, out;
  cv::undistortPoints(in, out, cv::Mat(K_), dist_);
  return out[0];
}

cv::Vec3d CameraModel::pixelToRay(const cv::Point2d & px) const
{
  const cv::Point2d n = normalize(px);
  return R_ * cv::Vec3d(n.x, n.y, 1.0);
}

bool CameraModel::rayToPlaneZ(const cv::Vec3d & ray, double z, cv::Point2d & xy) const
{
  if (std::abs(ray[2]) < kMinRayZ) {
    return false;
  }
  const double t = (z - center_[2]) / ray[2];
  if (t <= 0.0) {
    return false;
  }
  xy = {center_[0] + t * ray[0], center_[1] + t * ray[1]};
  return true;
}

bool CameraModel::pixelToFloor(const cv::Point2d & px, cv::Point2d & xy) const
{
  return rayToPlaneZ(pixelToRay(px), floor_z_, xy);
}

bool CameraModel::project(const cv::Vec3d & p_base, cv::Point2d & px) const
{
  const cv::Vec3d p = R_.t() * (p_base - center_);
  if (p[2] <= 1e-9) {
    return false;
  }
  px = {K_(0, 0) * p[0] / p[2] + K_(0, 2), K_(1, 1) * p[1] / p[2] + K_(1, 2)};
  return true;
}

void CameraModel::floorMaps(cv::Mat & map_x, cv::Mat & map_y) const
{
  if (!maps_valid_ || map_x_.rows != height_ || map_x_.cols != width_) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    map_x_.create(height_, width_, CV_32F);
    map_y_.create(height_, width_, CV_32F);
    std::vector<cv::Point2d> px;
    px.reserve(static_cast<size_t>(width_) * height_);
    for (int v = 0; v < height_; ++v) {
      for (int u = 0; u < width_; ++u) {
        px.emplace_back(u, v);
      }
    }
    std::vector<cv::Point2d> norm;
    if (has_distortion_) {
      cv::undistortPoints(px, norm, cv::Mat(K_), dist_);
    } else {
      norm.reserve(px.size());
      for (const auto & p : px) {
        norm.emplace_back((p.x - K_(0, 2)) / K_(0, 0), (p.y - K_(1, 2)) / K_(1, 1));
      }
    }
    size_t i = 0;
    for (int v = 0; v < height_; ++v) {
      auto * rx = map_x_.ptr<float>(v);
      auto * ry = map_y_.ptr<float>(v);
      for (int u = 0; u < width_; ++u, ++i) {
        cv::Point2d xy;
        if (rayToPlaneZ(R_ * cv::Vec3d(norm[i].x, norm[i].y, 1.0), floor_z_, xy)) {
          rx[u] = static_cast<float>(xy.x);
          ry[u] = static_cast<float>(xy.y);
        } else {
          rx[u] = nan;
          ry[u] = nan;
        }
      }
    }
    maps_valid_ = true;
  }
  map_x = map_x_;
  map_y = map_y_;
}

}  // namespace stair_climber_vision
