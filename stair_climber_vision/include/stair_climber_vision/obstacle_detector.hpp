// Obstacle detector: bearing of the tube in front of the stairs (task 6).
#ifndef STAIR_CLIMBER_VISION__OBSTACLE_DETECTOR_HPP_
#define STAIR_CLIMBER_VISION__OBSTACLE_DETECTOR_HPP_

#include <string>
#include <vector>

#include <opencv2/core.hpp>

#include "stair_climber_vision/camera_model.hpp"
#include "stair_climber_vision/stair_detector.hpp"

namespace stair_climber_vision
{

struct ObstacleParams
{
  /// "floor_contrast": anything whose colour differs from the floor in front of the robot.
  /// "color": pixels inside an HSV range (use it once the tube's colour is known).
  /// "vertical_edges": a pair of edges that are vertical in 3D and rise above the horizon (the
  /// sides of the tube). Does not use the colour of the floor or of the tube.
  std::string method = "floor_contrast";
  double floor_sample_height = 0.15;   ///< bottom strip used to learn the floor colour (fraction)
  double floor_sample_width = 1.0;     ///< centred width of that strip (fraction)
  /// Fixed floor colour (OpenCV 8-bit Lab). Empty = learn it from the bottom strip every frame.
  /// Use it if the obstacle can cover more than half of that strip.
  std::vector<double> floor_lab;
  /// When learning the floor colour, ignore the strip columns covered by a vertical object: a
  /// column whose colour runs from the bottom of the image to above the horizon with steps
  /// below `vertical_step_threshold` and a total change below `vertical_drift_threshold`
  /// (Lab, 8-bit scale). 0 disables it.
  double vertical_step_threshold = 10.0;
  double vertical_drift_threshold = 25.0;
  /// Lab (8-bit OpenCV scale) thresholds against the floor colour. A shadow makes the floor
  /// darker without changing its colour, so darkening alone must be large to count.
  double chroma_threshold = 12.0;      ///< distance in (a, b) to count as "not floor"
  double bright_threshold = 90.0;      ///< L above the lit floor (75th percentile) by more than this
  double dark_threshold = 90.0;        ///< L below the floor by more than this: "not floor"
  cv::Scalar hsv_low{5, 100, 80};      ///< "color" method, OpenCV HSV (H in 0-179)
  cv::Scalar hsv_high{25, 255, 255};   ///< if hsv_low H > hsv_high H the hue range wraps
  /// "color" method: the HSV range is the background (floor and stairs), not the tube: the tube is
  /// what is outside it. For a tube with little colour (grey) on a coloured floor (beige).
  bool hsv_background = false;
  int morph_kernel = 5;                ///< open/close kernel size [px]
  /// Only accept obstacles that rise above the horizon (taller than the camera height), so
  /// marks on the floor are never obstacles. Turn it off for an obstacle lower than the camera.
  bool require_vertical = true;
  double min_area = 0.004;             ///< minimum blob area, fraction of the image
  double max_distance = 0.8;           ///< [m] only look at floor closer than this
  double stair_margin = 0.03;          ///< [m] ignore floor beyond (stair edge - margin)
  /// [m] Tube radius: grey PVC tube of 11 cm diameter (team data, 2026-12-16).
  double tube_radius = 0.055;
  /// A tube stands on the floor along an arc; a riser or a wall, along a straight line. A blob
  /// whose bottom edge is a straight line (within `straight_base_tolerance`, fraction of the
  /// image width) is not an obstacle if that line is longer than `max_base_length` on the
  /// floor, or longer than `tube_radius` where a tube's base would look curved (close to the
  /// camera). 1.5 x the 11 cm tube diameter (the factor is ESTIMADO). 0 disables the test.
  double max_base_length = 0.165;
  double straight_base_tolerance = 0.005;

  // --- "vertical_edges" ---
  double edge_canny_low = 20.0;        ///< Canny on each Lab channel (blurred 5x5)
  double edge_canny_high = 60.0;
  double edge_min_length = 0.10;       ///< shortest segment, fraction of the image height
  double edge_max_gap = 0.03;          ///< largest gap inside a segment, fraction of the width
  /// [rad] An edge is vertical in 3D if the plane through the camera and the edge is vertical
  /// within this. A wrong posture tilts the planes of the edges near the image sides.
  double edge_vertical_tolerance = 0.10;
};

struct ObstacleResult
{
  bool detected = false;
  double angle = 0.0;          ///< [rad] bearing of the obstacle in base_link (+ = left)
  double angle_left = 0.0;     ///< [rad] azimuth of the blob's left edge, from the camera
  double angle_right = 0.0;    ///< [rad] azimuth of the blob's right edge, from the camera
  std::vector<cv::Point> contour;
  cv::Point2d contact_px{0, 0};
  cv::Mat mask;                ///< candidate pixels (debug)
};

/// Work shared by several detect() calls on the same image with different camera poses (robot
/// postures): colour conversion, candidate mask, connected regions. Use a new one for every
/// image (a new image can reuse the memory of the previous one).
struct ObstacleCache
{
  const uint8_t * image = nullptr;
  cv::Size size;
  cv::Mat lab, smooth;               ///< floor_contrast: Lab image and its 5x5 blur
  std::vector<cv::Mat> lab_f;        ///< float Lab channels
  bool has_segments = false;
  std::vector<cv::Vec4f> vertical_segments;   ///< "vertical_edges": near-vertical image segments
  bool has_cand = false;
  cv::Vec3d ref{0, 0, 0};            ///< floor colour the mask was made with
  cv::Mat cand;                      ///< candidate mask after morphology
  cv::Mat labels;                    ///< its connected regions
  int num_labels = 0;
};

/// Finds the obstacle (the fixed tube) on the floor between the robot and the stairs and
/// returns the bearing of its axis in base_link. The axis direction is halfway between the
/// silhouette edges; its distance comes from where the tube touches the floor. If one edge is
/// out of the image, the other edge and `tube_radius` are used.
class ObstacleDetector
{
public:
  explicit ObstacleDetector(const ObstacleParams & p = ObstacleParams()) : p_(p) {}
  void setParams(const ObstacleParams & p) {p_ = p;}
  const ObstacleParams & params() const {return p_;}

  /// `stairs` is optional (nullptr): when detected with a distance, the floor beyond the
  /// stair edge is excluded so the riser is not mistaken for the obstacle.
  /// `cache` (optional): the same one for every call on this image, a new one per image.
  ObstacleResult detect(
    const cv::Mat & bgr, const CameraModel & cam, const StairResult * stairs,
    ObstacleCache * cache = nullptr) const;

private:
  ObstacleResult detectVertical(
    const cv::Mat & bgr, const CameraModel & cam, const StairResult * stairs,
    ObstacleCache & cache) const;

  ObstacleParams p_;
};

}  // namespace stair_climber_vision

#endif  // STAIR_CLIMBER_VISION__OBSTACLE_DETECTOR_HPP_
