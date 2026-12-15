// Pinhole camera model placed in base_link: pixel <-> ray, floor projection (task 6).
#ifndef STAIR_CLIMBER_VISION__CAMERA_MODEL_HPP_
#define STAIR_CLIMBER_VISION__CAMERA_MODEL_HPP_

#include <opencv2/core.hpp>

namespace stair_climber_vision
{

/// Pinhole camera placed in the robot frame (base_link, REP-103: x forward, y left, z up).
///
/// The rotation maps vectors from the camera *optical* frame (x right, y down, z forward)
/// to base_link. The floor is the horizontal plane z = floor_z in base_link.
class CameraModel
{
public:
  CameraModel() = default;

  /// Intrinsics for an image of the given size. `dist` may be empty (no distortion).
  void setIntrinsics(const cv::Matx33d & K, const cv::Mat & dist, int width, int height);

  /// Intrinsics from the horizontal field of view only (used when there is no camera_info).
  void setIntrinsicsFromHfov(double hfov, int width, int height);

  /// Pose of the optical frame in base_link.
  void setExtrinsics(const cv::Matx33d & R_base_optical, const cv::Vec3d & center);

  void setFloorZ(double floor_z) {floor_z_ = floor_z; maps_valid_ = false;}

  /// Rescale the intrinsics to a resized image (s = new_width / old_width).
  CameraModel scaled(double s) const;

  /// Optical frame of a camera_link with the given roll/pitch/yaw in base_link
  /// (pitch > 0 looks down, yaw > 0 looks left).
  static cv::Matx33d opticalRotationFromRpy(double roll, double pitch, double yaw);

  /// Rotation from the optical frame to the camera_link frame (x forward, y left, z up).
  static cv::Matx33d linkFromOptical();

  /// Ray direction (not normalized) in base_link through pixel `px`.
  cv::Vec3d pixelToRay(const cv::Point2d & px) const;

  /// Intersect a ray from the camera centre with the plane z = `z`. Fails if the ray is
  /// (almost) parallel to the plane or the plane is behind the camera.
  bool rayToPlaneZ(const cv::Vec3d & ray, double z, cv::Point2d & xy) const;

  /// Floor point (base_link x, y) seen at pixel `px`.
  bool pixelToFloor(const cv::Point2d & px, cv::Point2d & xy) const;

  /// Project a base_link point to the image (no distortion). Returns false if behind the camera.
  bool project(const cv::Vec3d & p_base, cv::Point2d & px) const;

  /// Per-pixel floor coordinates (CV_32F, NaN where the pixel does not see the floor).
  /// Cached until the model changes.
  void floorMaps(cv::Mat & map_x, cv::Mat & map_y) const;

  bool valid() const {return width_ > 0 && height_ > 0;}
  int width() const {return width_;}
  int height() const {return height_;}
  const cv::Vec3d & center() const {return center_;}
  double floorZ() const {return floor_z_;}
  const cv::Matx33d & K() const {return K_;}

private:
  cv::Point2d normalize(const cv::Point2d & px) const;

  cv::Matx33d K_ = cv::Matx33d::eye();
  cv::Mat dist_;
  bool has_distortion_ = false;
  int width_ = 0;
  int height_ = 0;
  cv::Matx33d R_ = cv::Matx33d::eye();
  cv::Vec3d center_{0.0, 0.0, 0.0};
  double floor_z_ = 0.0;

  mutable bool maps_valid_ = false;
  mutable cv::Mat map_x_;
  mutable cv::Mat map_y_;
};

/// Wrap an angle to (-pi, pi].
double wrapAngle(double a);

}  // namespace stair_climber_vision

#endif  // STAIR_CLIMBER_VISION__CAMERA_MODEL_HPP_
