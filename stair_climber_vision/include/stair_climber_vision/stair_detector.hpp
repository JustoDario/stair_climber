// Stair detector: angle between the robot heading and the perpendicular to the stairs (task 6).
#ifndef STAIR_CLIMBER_VISION__STAIR_DETECTOR_HPP_
#define STAIR_CLIMBER_VISION__STAIR_DETECTOR_HPP_

#include <vector>

#include <opencv2/core.hpp>

#include "stair_climber_vision/camera_model.hpp"

namespace stair_climber_vision
{

struct StairParams
{
  int blur_kernel = 5;                 ///< Gaussian blur size before Canny (odd, 0 = off)
  double canny_low = 20.0;
  double canny_high = 60.0;
  int hough_threshold = 30;            ///< HoughLinesP accumulator threshold
  double hough_min_length = 0.15;      ///< Minimum segment length, fraction of image width
  double hough_max_gap = 0.03;         ///< Maximum gap inside a segment, fraction of image width
  double max_image_tilt = 0.6;         ///< [rad] keep image segments flatter than this
  double horizon_margin = 0.02;        ///< reject rays closer than this (|z| of unit ray) to horizontal
  double min_plane_tilt = 0.05;        ///< reject edges whose view plane is flatter (sine)
  double max_floor_distance = 1.5;     ///< [m] ignore floor segments farther than this
  double max_angle = 1.0;              ///< [rad] largest plausible |angle| to the stairs
  double cluster_tolerance = 0.12;     ///< [rad] segments this close to the main direction are edges
  /// Sum over inliers of (length * view-plane tilt) / image width needed to detect.
  double min_support = 0.1;
};

struct StairResult
{
  bool detected = false;
  double angle = 0.0;        ///< [rad] yaw of the stair normal in base_link (+ = turn left)
  bool has_distance = false;
  /// [m] base_link origin to the base of the first riser, along the normal. Internal use only
  /// (the obstacle detector ignores the floor beyond it); it is not published.
  double distance = 0.0;
  double support = 0.0;
  std::vector<cv::Vec4f> segments;   ///< all candidate segments (image px)
  std::vector<cv::Vec4f> inliers;    ///< segments that voted for the stair direction
  cv::Vec4f base_segment{0, 0, 0, 0};  ///< nearest floor edge (image px), valid if has_distance
};

/// Finds the stair edges (riser base, nosings) as horizontal 3D lines and returns the angle
/// between the robot's forward axis and the perpendicular to the stairs.
///
/// Every horizontal edge of the stairs is parallel to the floor, and a central projection
/// onto a horizontal plane keeps that direction, whatever the edge's height. So each image
/// segment is projected onto the floor (rays going down) or onto a plane above the camera
/// (rays going up), and the dominant direction is taken from a length-weighted histogram.
class StairDetector
{
public:
  explicit StairDetector(const StairParams & p = StairParams()) : p_(p) {}
  void setParams(const StairParams & p) {p_ = p;}
  const StairParams & params() const {return p_;}

  StairResult detect(const cv::Mat & gray, const CameraModel & cam) const;

private:
  StairParams p_;
};

}  // namespace stair_climber_vision

#endif  // STAIR_CLIMBER_VISION__STAIR_DETECTOR_HPP_
