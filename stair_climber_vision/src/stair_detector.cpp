// Stair detector (see stair_detector.hpp and README.md).
#include "stair_climber_vision/stair_detector.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <opencv2/imgproc.hpp>

namespace stair_climber_vision
{

namespace
{

constexpr int kBins = 180;

struct Candidate
{
  cv::Vec4f seg;
  double dir;        // direction of the projected line in [0, pi)
  double weight;     // image length [px]
  bool on_floor;     // projected onto the floor (gives a distance)
  cv::Point2d mid;   // projected midpoint (valid if on_floor)
};

double unitZ(const cv::Vec3d & r)
{
  return r[2] / cv::norm(r);
}

// Angular difference between two line directions (period pi), in [0, pi/2].
double lineDiff(double a, double b)
{
  double d = std::fmod(std::abs(a - b), M_PI);
  return std::min(d, M_PI - d);
}

}  // namespace

StairResult StairDetector::detect(const cv::Mat & gray, const CameraModel & cam) const
{
  StairResult res;
  if (gray.empty() || !cam.valid()) {
    return res;
  }

  cv::Mat work;
  if (p_.blur_kernel >= 3) {
    const int k = p_.blur_kernel | 1;
    cv::GaussianBlur(gray, work, cv::Size(k, k), 0.0);
  } else {
    work = gray;
  }
  cv::Mat edges;
  cv::Canny(work, edges, p_.canny_low, p_.canny_high);

  std::vector<cv::Vec4i> lines;
  const double w = gray.cols;
  cv::HoughLinesP(
    edges, lines, 1.0, CV_PI / 180.0, p_.hough_threshold,
    std::max(2.0, p_.hough_min_length * w), std::max(1.0, p_.hough_max_gap * w));

  std::vector<Candidate> cands;
  for (const auto & l : lines) {
    const cv::Vec4f seg(l[0], l[1], l[2], l[3]);
    const double dx = seg[2] - seg[0];
    const double dy = seg[3] - seg[1];
    if (std::atan2(std::abs(dy), std::abs(dx)) > p_.max_image_tilt) {
      continue;
    }
    res.segments.push_back(seg);

    const cv::Vec3d r1 = cam.pixelToRay({seg[0], seg[1]});
    const cv::Vec3d r2 = cam.pixelToRay({seg[2], seg[3]});
    const double z1 = unitZ(r1), z2 = unitZ(r2);
    const bool below = z1 < -p_.horizon_margin && z2 < -p_.horizon_margin;
    const bool above = z1 > p_.horizon_margin && z2 > p_.horizon_margin;
    if (!below && !above) {
      continue;  // crosses the horizon: not a horizontal 3D line
    }
    // The 3D edge lies in the plane through the camera centre and both rays (normal m).
    // If the edge is horizontal its direction is m x z = (m_y, -m_x, 0). The sine of the
    // plane's tilt says how well that direction is conditioned: edges seen close to the
    // horizon give almost horizontal planes and their direction is unreliable.
    const cv::Vec3d m = r1.cross(r2);
    const double mxy = std::hypot(m[0], m[1]);
    const double tilt = mxy / cv::norm(m);
    if (tilt < p_.min_plane_tilt) {
      continue;
    }
    double dir = std::atan2(-m[0], m[1]);
    dir = std::fmod(dir + 2.0 * M_PI, M_PI);

    // Edges seen looking down are assumed to lie on the floor (used for the distance only).
    cv::Point2d mid;
    if (below) {
      cv::Point2d g1, g2;
      if (!cam.rayToPlaneZ(r1, cam.floorZ(), g1) || !cam.rayToPlaneZ(r2, cam.floorZ(), g2)) {
        continue;
      }
      if (cv::norm(g1) > p_.max_floor_distance || cv::norm(g2) > p_.max_floor_distance) {
        continue;
      }
      mid = 0.5 * (g1 + g2);
    }
    cands.push_back({seg, dir, std::hypot(dx, dy) * tilt, below, mid});
  }
  if (cands.empty()) {
    return res;
  }

  // Length-weighted histogram of directions, smoothed over the cluster tolerance (period pi).
  std::vector<double> hist(kBins, 0.0);
  for (const auto & c : cands) {
    hist[static_cast<int>(c.dir / M_PI * kBins) % kBins] += c.weight;
  }
  const int half = std::max(1, static_cast<int>(p_.cluster_tolerance / M_PI * kBins));
  std::vector<double> smooth(kBins, 0.0);
  for (int b = 0; b < kBins; ++b) {
    for (int k = -half; k <= half; ++k) {
      smooth[b] += hist[(b + k + kBins) % kBins];
    }
  }

  // Candidate directions: local maxima with enough support and a plausible stair angle.
  // A patterned floor (tiles, boards) gives other families of floor lines; with the camera
  // this low the only stair edge in view is often the base of the first riser, which is also
  // a floor line. It is the farthest one: the riser hides the floor beyond it, so every other
  // floor line is closer, measured along its own normal. So the family that reaches farthest
  // wins (ties: the stronger one).
  const auto normalOf = [](double d) {return cv::Point2d(std::sin(d), -std::cos(d));};
  int best_bin = -1;
  double best_reach = -1.0, best_support = 0.0;
  for (int b = 0; b < kBins; ++b) {
    const double s = smooth[b];
    bool is_max = s >= p_.min_support * w;
    for (int k = 1; k <= half && is_max; ++k) {
      is_max = s >= smooth[(b + k) % kBins] && s > smooth[(b - k + kBins) % kBins];
    }
    const double d = (b + 0.5) * M_PI / kBins;
    if (!is_max || std::abs(d - M_PI_2) > p_.max_angle) {
      continue;
    }
    const cv::Point2d n = normalOf(d);
    double reach = 0.0;
    for (const auto & c : cands) {
      if (lineDiff(c.dir, d) > p_.cluster_tolerance) {
        continue;
      }
      if (c.on_floor) {
        reach = std::max(reach, n.dot(c.mid));
      }
    }
    if (reach > best_reach + 0.02 || (reach > best_reach - 0.02 && s > best_support)) {
      best_reach = std::max(reach, best_reach);
      best_support = s;
      best_bin = b;
    }
  }
  if (best_bin < 0) {
    return res;
  }
  const double peak = (best_bin + 0.5) * M_PI / kBins;

  // Weighted mean of the inliers using doubled angles (lines have period pi).
  double sx = 0.0, sy = 0.0, support = 0.0;
  const Candidate * base = nullptr;
  const cv::Point2d n = normalOf(peak);
  for (const auto & c : cands) {
    if (lineDiff(c.dir, peak) > p_.cluster_tolerance) {
      continue;
    }
    sx += c.weight * std::cos(2.0 * c.dir);
    sy += c.weight * std::sin(2.0 * c.dir);
    support += c.weight;
    res.inliers.push_back(c.seg);
    // Base of the first riser: the farthest floor edge (see above).
    if (c.on_floor && (!base || n.dot(c.mid) > n.dot(base->mid))) {
      base = &c;
    }
  }
  res.support = support / w;
  if (res.support < p_.min_support) {
    return res;
  }
  double dir = 0.5 * std::atan2(sy, sx);
  if (dir < 0.0) {
    dir += M_PI;
  }
  // Normal of the edge that points away from the robot: dir - pi/2 lies in [-pi/2, pi/2).
  res.angle = dir - M_PI_2;
  res.detected = true;
  if (base) {
    res.has_distance = true;
    res.distance = std::cos(res.angle) * base->mid.x + std::sin(res.angle) * base->mid.y;
    res.base_segment = base->seg;
  }
  return res;
}

}  // namespace stair_climber_vision
