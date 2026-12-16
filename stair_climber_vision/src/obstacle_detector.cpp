// Obstacle detector (see obstacle_detector.hpp and README.md).
#include "stair_climber_vision/obstacle_detector.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include <opencv2/imgproc.hpp>

namespace stair_climber_vision
{

namespace
{

// Percentile `q` (0-1) of one 8-bit channel over the non-zero pixels of `mask`.
double percentile8(const cv::Mat & ch, const cv::Mat & mask, double q)
{
  int hist[256] = {0};
  int n = 0;
  for (int r = 0; r < ch.rows; ++r) {
    const auto * p = ch.ptr<uint8_t>(r);
    const auto * m = mask.ptr<uint8_t>(r);
    for (int c = 0; c < ch.cols; ++c) {
      if (m[c]) {
        ++hist[p[c]];
        ++n;
      }
    }
  }
  int acc = 0;
  for (int i = 0; i < 256; ++i) {
    acc += hist[i];
    if (acc > q * n) {
      return i;
    }
  }
  return 255;
}

double labDist(const cv::Vec3b & a, const cv::Vec3b & b)
{
  const double dL = a[0] - b[0], da = a[1] - b[1], db = a[2] - b[2];
  return std::sqrt(dL * dL + da * da + db * db);
}

// First row (from the top) that sees the floor, per column; -1 if none.
std::vector<int> horizonRows(const CameraModel & cam)
{
  cv::Mat mx, my;
  cam.floorMaps(mx, my);
  std::vector<int> rows(mx.cols, -1);
  for (int c = 0; c < mx.cols; ++c) {
    for (int r = 0; r < mx.rows; ++r) {
      if (!std::isnan(mx.at<float>(r, c))) {
        rows[c] = r;
        break;
      }
    }
  }
  return rows;
}

// Columns of the bottom strip that are floor. The floor never reaches the horizon, so a column
// whose colour runs without a break from the bottom of the image to above the horizon is a
// vertical object standing in front of the camera (the tube when it fills the view). Columns
// that cannot be tested (no horizon in the image) count as floor.
// `smooth`: the Lab image blurred 5x5.
std::vector<bool> floorColumns(
  const cv::Mat & smooth, const CameraModel & cam, double step_thr, double drift_thr)
{
  const int W = smooth.cols, H = smooth.rows;
  const std::vector<int> horizons = horizonRows(cam);
  const int margin = std::max(2, H / 30);
  std::vector<bool> floor(W, true);
  for (int c = 0; c < W; ++c) {
    const int horizon = horizons[c];
    const int top = horizon - margin;
    if (horizon < 0 || top < 0) {
      continue;
    }
    const cv::Vec3b base = smooth.at<cv::Vec3b>(H - 1, c);
    bool continuous = true;
    for (int r = H - 2; r >= top && continuous; --r) {
      const cv::Vec3b v = smooth.at<cv::Vec3b>(r, c);
      continuous = labDist(v, smooth.at<cv::Vec3b>(r + 1, c)) <= step_thr &&
        labDist(v, base) <= drift_thr;
    }
    floor[c] = !continuous;
  }
  return floor;
}

double bearingOf(const CameraModel & cam, const cv::Point2d & px)
{
  cv::Point2d xy;
  if (cam.pixelToFloor(px, xy)) {
    return std::atan2(xy.y, xy.x);
  }
  const cv::Vec3d r = cam.pixelToRay(px);
  return std::atan2(r[1], r[0]);
}

// True if the blob stands on the floor along a straight line (a riser or a wall) rather than
// along an arc (a tube of radius `radius`): the line is longer than `max_len` [m], or longer than
// the radius and much straighter than a tube's base would look at that distance (close to the
// camera it bends clearly; far away it looks straight too). Columns whose bottom is the bottom of the image are left
// out: there the blob is cut by the image, not by the floor.
bool straightBase(
  const std::vector<cv::Point> & contour, const CameraModel & cam, int W, int H,
  double max_len, double radius, double tol_px)
{
  if (max_len <= 0.0) {
    return false;
  }
  std::vector<int> bottom(W, -1);
  for (const auto & pt : contour) {
    bottom[pt.x] = std::max(bottom[pt.x], pt.y);
  }
  std::vector<cv::Point2f> pts;
  for (int c = 0; c < W; ++c) {
    if (bottom[c] >= 0 && bottom[c] < H - 2) {
      pts.emplace_back(static_cast<float>(c), static_cast<float>(bottom[c]));
    }
  }
  if (pts.size() < 10) {
    return false;
  }
  // A straight line on the floor is a straight line in the image.
  cv::Vec4f line;
  cv::fitLine(pts, line, cv::DIST_HUBER, 0, 0.01, 0.01);
  std::vector<double> res;
  res.reserve(pts.size());
  for (const auto & p : pts) {
    res.push_back(std::abs((p.x - line[2]) * line[1] - (p.y - line[3]) * line[0]));
  }
  // 75th percentile: the rounded corners at both ends of the band stray from the line.
  std::vector<double> sorted(res);
  auto q = sorted.begin() + static_cast<std::ptrdiff_t>(0.75 * (sorted.size() - 1));
  std::nth_element(sorted.begin(), q, sorted.end());
  const double q75 = *q;
  if (q75 > tol_px) {
    return false;
  }
  // Length on the floor of the part that lies on the line.
  const cv::Point2d dir(line[0], line[1]);
  double tmin = 1e9, tmax = -1e9;
  cv::Point2d a, b;
  bool has_a = false, has_b = false;
  for (size_t i = 0; i < pts.size(); ++i) {
    if (res[i] > 2.0 * tol_px) {
      continue;
    }
    cv::Point2d xy;
    if (!cam.pixelToFloor(pts[i], xy)) {
      continue;
    }
    const double t = (pts[i].x - line[2]) * dir.x + (pts[i].y - line[3]) * dir.y;
    if (t < tmin) {
      tmin = t;
      a = xy;
      has_a = true;
    }
    if (t > tmax) {
      tmax = t;
      b = xy;
      has_b = true;
    }
  }
  if (!has_a || !has_b) {
    return false;
  }
  const double len = cv::norm(a - b);
  if (len > max_len) {
    return true;
  }
  if (len <= radius) {
    return false;
  }
  // Curvature a tube would show here: image rows between the base point and the point one
  // radius farther along the line of sight (the front of the tube vs. its tangent points).
  const cv::Point2d mid = 0.5 * (a + b);
  const cv::Vec3d c = cam.center();
  const cv::Point2d view = mid - cv::Point2d(c[0], c[1]);
  const double nv = cv::norm(view);
  cv::Point2d p0, p1;
  if (nv < 1e-6 || !cam.project({mid.x, mid.y, cam.floorZ()}, p0)) {
    return false;
  }
  const cv::Point2d far = mid + radius / nv * view;
  if (!cam.project({far.x, far.y, cam.floorZ()}, p1)) {
    return false;
  }
  // A tube's base would bend by `sag` px here; call the line straight only if it bends much less
  // (far from the camera a tube's base is almost straight too, and then it does not count).
  const double sag = std::abs(p0.y - p1.y);
  return sag > 4.0 && q75 <= 0.2 * sag;
}

}  // namespace

ObstacleResult ObstacleDetector::detect(
  const cv::Mat & bgr, const CameraModel & cam, const StairResult * stairs,
  ObstacleCache * cache) const
{
  ObstacleResult res;
  if (bgr.empty() || !cam.valid()) {
    return res;
  }
  const int W = bgr.cols, H = bgr.rows;
  ObstacleCache local;
  ObstacleCache & C = cache ? *cache : local;
  if (C.image != bgr.data || C.size != bgr.size()) {
    C = ObstacleCache();
    C.image = bgr.data;
    C.size = bgr.size();
  }

  if (p_.method == "vertical_edges") {
    return detectVertical(bgr, cam, stairs, C);
  }

  // 1. Pixels that look like an obstacle. Only the floor colour depends on the camera pose
  // (the floor sample skips columns covered up to the horizon): with the same floor colour as
  // a previous call on this image, the mask and its regions are reused.
  cv::Mat cand;
  cv::Vec3d ref(-1.0, -1.0, -1.0);
  if (p_.method == "color") {
    if (C.has_cand) {
      cand = C.cand.clone();
    } else {
      cv::Mat hsv;
      cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);
      if (p_.hsv_low[0] <= p_.hsv_high[0]) {
        cv::inRange(hsv, p_.hsv_low, p_.hsv_high, cand);
      } else {  // hue range wraps around 180 (reds)
        cv::Mat a, b;
        cv::inRange(hsv, p_.hsv_low, cv::Scalar(179, p_.hsv_high[1], p_.hsv_high[2]), a);
        cv::inRange(hsv, cv::Scalar(0, p_.hsv_low[1], p_.hsv_low[2]), p_.hsv_high, b);
        cand = a | b;
      }
      if (p_.hsv_background) {
        cv::bitwise_not(cand, cand);
      }
    }
  } else {
    if (C.lab.empty()) {
      cv::cvtColor(bgr, C.lab, cv::COLOR_BGR2Lab);
    }
    const cv::Mat & lab = C.lab;
    double L0, a0, b0;
    if (p_.floor_lab.size() == 3) {
      L0 = p_.floor_lab[0];
      a0 = p_.floor_lab[1];
      b0 = p_.floor_lab[2];
    } else {
      const int sh = std::clamp(static_cast<int>(p_.floor_sample_height * H), 1, H);
      const int sw = std::clamp(static_cast<int>(p_.floor_sample_width * W), 1, W);
      const cv::Rect roi((W - sw) / 2, H - sh, sw, sh);
      // Leave out the columns where a vertical object covers the strip (see floorColumns).
      cv::Mat sample(sh, sw, CV_8U, cv::Scalar(255));
      if (p_.vertical_step_threshold > 0.0) {
        if (C.smooth.empty()) {
          cv::GaussianBlur(lab, C.smooth, cv::Size(5, 5), 0);
        }
        const auto cols = floorColumns(C.smooth, cam, p_.vertical_step_threshold,
            p_.vertical_drift_threshold);
        int kept = 0;
        for (int c = 0; c < sw; ++c) {
          if (!cols[roi.x + c]) {
            sample.col(c).setTo(0);
          } else {
            ++kept;
          }
        }
        if (kept < 0.1 * sw) {   // nothing reliable left: use the whole strip
          sample.setTo(255);
        }
      }
      std::vector<cv::Mat> ch;
      cv::split(lab(roi), ch);
      // Brightness of the lit floor (part of the strip may be in shadow; shadows are allowed
      // to be much darker than the reference, but not brighter).
      L0 = percentile8(ch[0], sample, 0.75);
      a0 = percentile8(ch[1], sample, 0.5);
      b0 = percentile8(ch[2], sample, 0.5);
    }
    ref = cv::Vec3d(L0, a0, b0);
    if (C.has_cand && C.ref == ref) {
      cand = C.cand.clone();
    } else {
      if (C.lab_f.empty()) {
        cv::Mat labf;
        lab.convertTo(labf, CV_32F);
        cv::split(labf, C.lab_f);
      }
      const auto & c = C.lab_f;
      cv::Mat dL = c[0] - L0;
      cv::Mat da = c[1] - a0, db = c[2] - b0;
      cv::Mat chroma2 = da.mul(da) + db.mul(db);
      cand = (chroma2 > p_.chroma_threshold * p_.chroma_threshold) |
        (dL > p_.bright_threshold) | (dL < -p_.dark_threshold);
    }
  }

  const bool reused = C.has_cand && C.ref == ref;
  if (!reused) {
    if (p_.morph_kernel >= 2) {
      const cv::Mat k = cv::getStructuringElement(
        cv::MORPH_ELLIPSE, cv::Size(p_.morph_kernel, p_.morph_kernel));
      cv::morphologyEx(cand, cand, cv::MORPH_OPEN, k);
      cv::morphologyEx(cand, cand, cv::MORPH_CLOSE, k);
    }
    C.has_cand = true;
    C.ref = ref;
    C.cand = cand.clone();
    C.labels.release();
  }
  // Regions that rise above the horizon. The tube is much taller than the camera, so it always
  // crosses the horizon in the image; marks on the floor (texture, joints, light patches) never
  // do. Used below to keep only blobs that belong to such a region.
  cv::Mat tall_labels;
  std::vector<bool> tall;
  if (p_.require_vertical) {
    const std::vector<int> horizons = horizonRows(cam);
    if (C.labels.empty()) {
      C.num_labels = cv::connectedComponents(cand, C.labels, 8, CV_32S);
    }
    tall_labels = C.labels;
    const int n = C.num_labels;
    tall.assign(n, false);
    const int margin = std::max(2, H / 30);
    for (int r = 0; r < H; ++r) {
      const auto * l = tall_labels.ptr<int>(r);
      for (int c = 0; c < W; ++c) {
        // Above the horizon of its column (or at the top of the image if the horizon is
        // above it).
        if (l[c] > 0 && r <= std::max(0, horizons[c] - margin)) {
          tall[l[c]] = true;
        }
      }
    }
  }

  // 2. Only floor close to the robot and in front of the stairs.
  cv::Mat mx, my;
  cam.floorMaps(mx, my);
  cv::Mat dist2 = mx.mul(mx) + my.mul(my);   // NaN where the pixel does not see the floor
  cv::Mat valid = dist2 < p_.max_distance * p_.max_distance;  // NaN compares false
  if (stairs && stairs->detected && stairs->has_distance) {
    cv::Mat along = mx * std::cos(stairs->angle) + my * std::sin(stairs->angle);
    valid &= along < (stairs->distance - p_.stair_margin);
  }
  const cv::Mat cand_all = cand.clone();   // before cutting it to the search area
  cand &= valid;
  // Rows covered from one side of the image to the other are a riser or a wall seen square on
  // (when the stairs were not found), not a tube: leave them out of the blobs.
  std::vector<bool> full_row(H, false);
  for (int r = 0; r < H; ++r) {
    auto * m = cand_all.ptr<uint8_t>(r);
    full_row[r] = m[0] && m[W - 1] && cv::countNonZero(cand_all.row(r)) > 0.98 * W;
    if (full_row[r]) {
      cand.row(r).setTo(0);
    }
  }
  res.mask = cand;

  // 3. Nearest blob (lowest bottom in the image) that is large enough.
  std::vector<std::vector<cv::Point>> contours;
  cv::findContours(cand, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);
  const double min_area = p_.min_area * W * H;
  int best = -1, best_bottom = -1;
  double best_area = 0.0;
  for (size_t i = 0; i < contours.size(); ++i) {
    const double area = cv::contourArea(contours[i]);
    if (area < min_area) {
      continue;
    }
    if (p_.require_vertical) {
      const cv::Point & pt = contours[i][0];   // a contour pixel belongs to the blob
      const int label = tall_labels.at<int>(pt.y, pt.x);
      if (label <= 0 || !tall[label]) {
        continue;
      }
    }
    // A blob cut by a side of the image shows only part of the arc of a tube's base, which can
    // look straight: then it is ruled out only by a straight base longer than any chord of the
    // tube's base (its diameter), as for one edge with vertical_edges.
    const cv::Rect box = cv::boundingRect(contours[i]);
    const bool cut = box.x <= 1 || box.br().x >= W - 1;
    if (straightBase(contours[i], cam, W, H,
        cut ? 2.0 * p_.tube_radius : p_.max_base_length,
        cut ? std::numeric_limits<double>::infinity() : p_.tube_radius,
        p_.straight_base_tolerance * W))
    {
      continue;   // a riser or a wall, not a tube
    }
    // Nearest first (lowest in the image); several touching the bottom: the largest.
    const int bottom = cv::boundingRect(contours[i]).br().y;
    if (bottom > best_bottom + 2 || (bottom >= best_bottom - 2 && area > best_area)) {
      best_bottom = std::max(bottom, best_bottom);
      best_area = area;
      best = static_cast<int>(i);
    }
  }
  if (best < 0) {
    return res;
  }
  const auto & cont = contours[best];
  const cv::Rect bb = cv::boundingRect(cont);

  // Contact point: mean x of the lowest contour points.
  double sx = 0.0;
  int n = 0;
  for (const auto & pt : cont) {
    if (pt.y >= bb.br().y - 3) {
      sx += pt.x;
      ++n;
    }
  }
  res.contact_px = {sx / n, static_cast<double>(bb.br().y - 1)};
  res.contour = cont;
  res.detected = true;

  // Silhouette edges, as azimuths seen from the camera. For a vertical object the rays to its
  // left and right edges lie in vertical planes, so the azimuth does not depend on the row.
  // The edges are measured on the whole region the blob belongs to, below the horizon: the
  // search area (in front of the stairs) can leave only a thin strip of a close tube.
  cv::Mat blob = cv::Mat::zeros(H, W, CV_8U);
  cv::Rect rows_box = bb;
  const int label = p_.require_vertical ?
    tall_labels.at<int>(cont[0].y, cont[0].x) : 0;
  if (label > 0) {
    blob = (tall_labels == label) & (dist2 == dist2);   // NaN != NaN: pixels that see the floor
    for (int r = 0; r < H; ++r) {
      if (full_row[r]) {
        blob.row(r).setTo(0);
      }
    }
    rows_box = cv::boundingRect(blob);
  } else {
    cv::drawContours(blob, contours, best, cv::Scalar(255), cv::FILLED);
  }
  std::vector<double> lefts, rights;
  int rows_clipped_l = 0, rows_clipped_r = 0;
  for (int r = rows_box.y; r < rows_box.br().y; ++r) {
    const auto * m = blob.ptr<uint8_t>(r);
    int l = -1, rr = -1;
    for (int c = rows_box.x; c < rows_box.br().x; ++c) {
      if (m[c]) {
        if (l < 0) {
          l = c;
        }
        rr = c;
      }
    }
    if (l < 0) {
      continue;
    }
    if (l <= 1) {
      ++rows_clipped_l;
    } else {
      const cv::Vec3d ray = cam.pixelToRay(cv::Point2d(l, r));
      lefts.push_back(std::atan2(ray[1], ray[0]));
    }
    if (rr >= W - 2) {
      ++rows_clipped_r;
    } else {
      const cv::Vec3d ray = cam.pixelToRay(cv::Point2d(rr, r));
      rights.push_back(std::atan2(ray[1], ray[0]));
    }
  }
  // The edge of a vertical object has the same azimuth in every row; a shadow or a floor patch
  // stuck to the blob does not. Take the azimuth shared by most rows (within +-1 deg) and
  // average those rows.
  auto mode = [](const std::vector<double> & v) {
      const double tol = 1.0 * M_PI / 180.0;
      std::vector<double> s(v);
      std::sort(s.begin(), s.end());
      size_t best_i = 0, best_n = 0;
      for (size_t i = 0, j = 0; i < s.size(); ++i) {
        while (s[i] - s[j] > 2.0 * tol) {
          ++j;
        }
        if (i - j + 1 > best_n) {
          best_n = i - j + 1;
          best_i = j;
        }
      }
      double sum = 0.0;
      for (size_t k = best_i; k < best_i + best_n; ++k) {
        sum += s[k];
      }
      return sum / best_n;
    };
  const bool clipped_l = lefts.size() < 3 || rows_clipped_l > static_cast<int>(lefts.size());
  const bool clipped_r = rights.size() < 3 || rows_clipped_r > static_cast<int>(rights.size());
  const double az_left = lefts.empty() ? 0.0 : mode(lefts);   // valid if !clipped_l
  const double az_right = rights.empty() ? 0.0 : mode(rights);
  res.angle_left = az_left;
  res.angle_right = az_right;
  cv::Point2d contact_xy;
  if (!cam.pixelToFloor(res.contact_px, contact_xy) || (clipped_l && clipped_r) ||
    (!clipped_l && !clipped_r && az_left <= az_right))
  {
    res.angle = bearingOf(cam, res.contact_px);   // only the floor contact is left
    return res;
  }
  // d: distance from the camera to the front of the tube (floor contact). If the contact is
  // below the image, d is the bottom row's floor distance, an upper bound (the tube hides it).
  const cv::Vec3d c = cam.center();
  const double d = std::hypot(contact_xy.x - c[0], contact_xy.y - c[1]);
  double az, D;
  if (!clipped_l && !clipped_r) {
    // Axis of a vertical cylinder: halfway between the edges, at D = d / (1 - sin(half width)).
    az = 0.5 * (az_left + az_right);
    D = d / std::max(0.05, 1.0 - std::sin(0.5 * (az_left - az_right)));
  } else {
    // One edge is out of the image (tube close and off-centre): use the visible edge and the
    // tube radius.
    const double R = p_.tube_radius;
    D = d + R;
    const double half = std::asin(std::min(1.0, R / D));
    az = clipped_l ? az_right + half : az_left - half;
  }
  res.angle = std::atan2(c[1] + D * std::sin(az), c[0] + D * std::cos(az));
  return res;
}

// --- "vertical_edges" -------------------------------------------------------------------------
//
// The sides of a vertical tube are vertical lines in 3D. The plane through the camera and such a
// line is vertical, so (as for the stairs, but with vertical instead of horizontal edges) the
// normal m of the plane through the camera and an image segment tells whether the segment can be
// a vertical edge (m_z ~ 0) and at which azimuth it stands. All segments of one edge share that
// azimuth, even if the contrast changes along the edge (floor behind the bottom, riser or wall
// behind the top), so segments are grouped by azimuth. A floor line pointing away from the robot
// has the same image as a vertical line, but it never rises above the horizon; the tube (taller
// than the camera) always does.

namespace
{

struct VerticalEdge
{
  double az = 0.0;           // [rad] azimuth of the vertical plane, from the camera
  double weight = 0.0;       // total segment length [px]
  double top_z = -1.0;       // highest unit-ray z along the edge
  double bottom_z = 1.0;     // lowest unit-ray z
  cv::Point2d top_px, bottom_px;
  bool partial = false;      // leaves the image through a side before the horizon (pairs only)
  bool has_contact = false;  // the bottom is on the floor, inside the image
  double contact = 0.0;      // [m] camera to the bottom of the edge, on the floor
};

}  // namespace

ObstacleResult ObstacleDetector::detectVertical(
  const cv::Mat & bgr, const CameraModel & cam, const StairResult * stairs,
  ObstacleCache & C) const
{
  ObstacleResult res;
  const int W = bgr.cols, H = bgr.rows;
  if (C.lab.empty()) {
    cv::cvtColor(bgr, C.lab, cv::COLOR_BGR2Lab);
  }
  if (C.smooth.empty()) {
    cv::GaussianBlur(C.lab, C.smooth, cv::Size(5, 5), 0);
  }

  // 1. Near-vertical image segments (do not depend on the camera pose: shared by postures).
  if (!C.has_segments) {
    std::vector<cv::Mat> ch;
    cv::split(C.smooth, ch);
    cv::Mat edges = cv::Mat::zeros(H, W, CV_8U), e;
    for (const auto & c : ch) {
      cv::Canny(c, e, p_.edge_canny_low, p_.edge_canny_high);
      edges |= e;
    }
    const double min_len = std::max(4.0, p_.edge_min_length * H);
    std::vector<cv::Vec4i> lines;
    cv::HoughLinesP(edges, lines, 1.0, CV_PI / 180.0, std::max(8, static_cast<int>(0.5 * min_len)),
      min_len, std::max(1.0, p_.edge_max_gap * W));
    for (const auto & l : lines) {
      // Loose image test; the 3D test below is the real one.
      if (std::atan2(std::abs(l[2] - l[0]), std::abs(l[3] - l[1])) < 0.5) {
        C.vertical_segments.emplace_back(l[0], l[1], l[2], l[3]);
      }
    }
    C.has_segments = true;
  }

  // 2. Keep the segments that are vertical in 3D and group them by azimuth.
  auto unitZ = [](const cv::Vec3d & r) {return r[2] / cv::norm(r);};
  const double sin_tol = std::sin(p_.edge_vertical_tolerance);
  struct Seg
  {
    double az, w;
    cv::Point2d a, b;
    double za, zb;
  };
  std::vector<Seg> segs;
  for (const auto & l : C.vertical_segments) {
    const cv::Point2d a(l[0], l[1]), b(l[2], l[3]);
    const cv::Vec3d r1 = cam.pixelToRay(a), r2 = cam.pixelToRay(b);
    const cv::Vec3d m = r1.cross(r2);
    const double nm = cv::norm(m);
    if (nm < 1e-12 || std::abs(m[2]) / nm > sin_tol) {
      continue;
    }
    cv::Vec3d d(m[1], -m[0], 0.0);   // horizontal direction inside the plane
    if (d.dot(r1 + r2) < 0.0) {
      d = -d;
    }
    segs.push_back({std::atan2(d[1], d[0]), cv::norm(b - a), a, b, unitZ(r1), unitZ(r2)});
  }
  std::sort(segs.begin(), segs.end(), [](const Seg & x, const Seg & y) {return x.az < y.az;});
  const double group_tol = 0.6 * M_PI / 180.0;
  std::vector<VerticalEdge> edges;
  for (size_t i = 0; i < segs.size(); ) {
    size_t j = i;
    VerticalEdge e;
    double sum = 0.0;
    while (j < segs.size() && segs[j].az - segs[i].az <= 2.0 * group_tol) {
      const Seg & s = segs[j];
      sum += s.w * s.az;
      e.weight += s.w;
      for (int k = 0; k < 2; ++k) {
        const double z = k ? s.zb : s.za;
        const cv::Point2d & px = k ? s.b : s.a;
        if (z > e.top_z) {
          e.top_z = z;
          e.top_px = px;
        }
        if (z < e.bottom_z) {
          e.bottom_z = z;
          e.bottom_px = px;
        }
      }
      ++j;
    }
    e.az = sum / e.weight;
    i = j;
    // Taller than the camera: rises above the horizon. Floor lines never do. Near the image
    // sides a vertical edge can leave the image before the horizon: such an edge is only used
    // together with another one (a pair of sides).
    if (e.top_z < 0.02) {
      if (e.top_px.x > 2 && e.top_px.x < W - 3) {
        continue;
      }
      e.partial = true;
    }
    cv::Point2d xy;
    if (e.bottom_z < -0.02 && e.bottom_px.y < H - 3 && cam.pixelToFloor(e.bottom_px, xy)) {
      const cv::Vec3d c = cam.center();
      e.has_contact = true;
      e.contact = std::hypot(xy.x - c[0], xy.y - c[1]);
      // An edge that ends at the base of the stairs ends there because the contrast does (the
      // floor in front has the colour of the tube), not because it touches the floor there.
      if (stairs && stairs->detected && stairs->has_distance &&
        xy.x * std::cos(stairs->angle) + xy.y * std::sin(stairs->angle) >
        stairs->distance - 2.0 * p_.stair_margin)
      {
        e.has_contact = false;
      }
    }
    edges.push_back(e);
  }

  // 3. Where the axis of a tube at azimuth `az` and distance `D` (from the camera) would be,
  // and whether it is in the search area.
  const cv::Vec3d c = cam.center();
  auto axisXY = [&](double az, double D) {
      return cv::Point2d(c[0] + D * std::cos(az), c[1] + D * std::sin(az));
    };
  auto inArea = [&](double az, double D, double R) {
      if (D - R > p_.max_distance) {
        return false;
      }
      if (stairs && stairs->detected && stairs->has_distance) {
        const cv::Point2d front = axisXY(az, D - R);
        const double along = front.x * std::cos(stairs->angle) + front.y * std::sin(stairs->angle);
        if (along > stairs->distance - p_.stair_margin) {
          return false;
        }
      }
      return true;
    };

  // Is the bottom of an edge where the tube touches the floor? There, just inside the tube the
  // colour changes (tube above, floor below) and just outside it does not (floor and floor). If
  // the edge only ends because the contrast does (tube on a floor of its own colour, edge seen
  // against the stairs), it is the other way round. `inside`: +1 if the tube is to the right.
  auto realContact = [&](const VerticalEdge & e, int inside) {
      if (!e.has_contact) {
        return false;
      }
      const int k = std::max(3, W / 80), dy = std::max(3, H / 60);
      const int x = static_cast<int>(std::lround(e.bottom_px.x));
      const int y = static_cast<int>(std::lround(e.bottom_px.y));
      const int xi = std::clamp(x + inside * k, 0, W - 1), xo = std::clamp(x - inside * k, 0, W - 1);
      const int ya = std::clamp(y - dy, 0, H - 1), yb = std::clamp(y + dy, 0, H - 1);
      const double in = labDist(C.smooth.at<cv::Vec3b>(ya, xi), C.smooth.at<cv::Vec3b>(yb, xi));
      const double out = labDist(C.smooth.at<cv::Vec3b>(ya, xo), C.smooth.at<cv::Vec3b>(yb, xo));
      return in > p_.vertical_step_threshold && out <= p_.vertical_step_threshold;
    };

  // 4. Pairs of edges: the two sides of the tube. With the radius known, the distance to the axis
  // comes from the angular width: D = R / sin(half width). The bottom of each side touches the
  // floor at a tangent point, D cos(half width) from the camera: an edge whose floor contact is
  // far from that is not the side of this tube (a wider object, or two unrelated edges). Without
  // a contact (same colour as the floor, or below the image) the edge is not checked.
  double best_D = std::numeric_limits<double>::infinity();
  int best_l = -1, best_r = -1;
  double best_az = 0.0;
  for (size_t l = 0; l < edges.size(); ++l) {
    for (size_t r = 0; r < edges.size(); ++r) {
      const double half = 0.5 * (edges[l].az - edges[r].az);
      if (half <= 0.0 || half >= 0.5 * M_PI) {
        continue;
      }
      const auto & L = edges[l];
      const auto & Rg = edges[r];
      const double R = p_.tube_radius;
      const double D = R / std::sin(half);
      const double tangent = D * std::cos(half);
      auto fits = [&](const VerticalEdge & e, int inside) {
          return !realContact(e, inside) ||
                 (e.contact > 0.7 * tangent && e.contact < 1.5 * tangent);
        };
      if (!fits(L, +1) || !fits(Rg, -1)) {
        continue;
      }
      const double az = 0.5 * (L.az + Rg.az);
      if (!inArea(az, D, R) || D >= best_D) {
        continue;
      }
      best_D = D;
      best_l = static_cast<int>(l);
      best_r = static_cast<int>(r);
      best_az = az;
    }
  }

  // 5. Only one side in view (tube close and off-centre): accept an edge only if, on one side
  // and up to the image border, the image above the edge's floor contact is one vertical object:
  // its colour runs without a break from there to above the horizon (the floor on the other side
  // ends at the horizon, or before it at the base of the stairs).
  int single = -1;
  int single_side = 0;   // +1: the tube is to the left of the edge (larger azimuth)
  if (best_l < 0 && p_.vertical_step_threshold > 0.0) {
    const std::vector<int> horizons = horizonRows(cam);
    const int margin = std::max(2, H / 30);
    auto continuous = [&](int col, int from_row) {
        const int top = horizons[col] - margin;
        if (horizons[col] < 0 || top < 0 || from_row <= top) {
          return false;
        }
        const cv::Vec3b base = C.smooth.at<cv::Vec3b>(from_row, col);
        for (int r = from_row - 1; r >= top; --r) {
          const cv::Vec3b v = C.smooth.at<cv::Vec3b>(r, col);
          if (labDist(v, C.smooth.at<cv::Vec3b>(r + 1, col)) > p_.vertical_step_threshold ||
            labDist(v, base) > p_.vertical_drift_threshold)
          {
            return false;
          }
        }
        return true;
      };
    auto objectFraction = [&](int from, int to, int row) {
        from = std::clamp(from, 0, W - 1);
        to = std::clamp(to, 0, W - 1);
        if (to < from) {
          return 0.0;
        }
        int n = 0;
        for (int k = from; k <= to; ++k) {
          n += continuous(k, row) ? 1 : 0;
        }
        return static_cast<double>(n) / (to - from + 1);
      };
    double best = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < edges.size(); ++i) {
      if (edges[i].partial) {
        continue;
      }
      const int x = static_cast<int>(std::lround(edges[i].bottom_px.x));
      const int row = std::clamp(static_cast<int>(edges[i].bottom_px.y) - 3, 0, H - 1);
      const int gap = std::max(2, W / 80);
      // Bottom of the object on one side (+1: left of the edge, -1: right), from `row` down
      // while the colour does not break.
      auto sideBase = [&](int sd) {
          std::vector<cv::Point> base;
          const int x0 = sd > 0 ? 0 : x + gap, x1 = sd > 0 ? x - gap : W - 1;
          for (int k = std::max(0, x0); k <= std::min(W - 1, x1); ++k) {
            const cv::Vec3b ref = C.smooth.at<cv::Vec3b>(row, k);
            int r = row;
            while (r + 1 < H &&
              labDist(C.smooth.at<cv::Vec3b>(r + 1, k), C.smooth.at<cv::Vec3b>(r, k)) <=
              p_.vertical_step_threshold &&
              labDist(C.smooth.at<cv::Vec3b>(r + 1, k), ref) <= p_.vertical_drift_threshold)
            {
              ++r;
            }
            base.emplace_back(k, r);
          }
          return base;
        };
      // The tube is on a side where one object covers the image from above the horizon down to
      // below the end of the edge (the tube's base comes closer to the camera away from its
      // side, or the tube reaches the bottom of the image), up to the image border. The end of a
      // riser or a wall stands on the floor along a straight line at the end of the edge.
      auto tubeSide = [&](int sd) {
          const double frac = sd > 0 ? objectFraction(0, x - gap, row) :
            objectFraction(x + gap, W - 1, row);
          if (frac <= 0.8) {
            return false;
          }
          auto base = sideBase(sd);
          if (base.empty()) {
            return false;
          }
          std::vector<int> rows;
          for (const auto & b : base) {
            rows.push_back(b.y);
          }
          std::nth_element(rows.begin(), rows.begin() + rows.size() / 2, rows.end());
          const int median = rows[rows.size() / 2];
          if (median < row + 3 + std::max(4, H / 40)) {
            return false;   // the object ends where the edge ends
          }
          // Only part of the tube's arc is in view, which can look straight: here only a straight
          // base longer than the tube diameter rules it out.
          return !straightBase(base, cam, W, H, 2.0 * p_.tube_radius,
                   std::numeric_limits<double>::infinity(), p_.straight_base_tolerance * W);
        };
      // If the bottom of the edge is where the tube stands on the floor, the base of the tube is
      // in view on its side: a circle of the known radius, tangent to the edge at that point.
      // Where the floor has the colour of the stairs, the test above cannot tell the tube from
      // the floor and the riser behind it (both look like one object), but this one can.
      // The bottom of an edge is only known to a few pixels, which close to the camera is a few
      // centimetres: the distance of the tangent point is searched around it. Returns the best
      // distance of the tangent point, or a negative value if no circle fits.
      auto circleFits = [&](int sd) {
          if (!edges[i].has_contact) {
            return -1.0;
          }
          const auto base = sideBase(sd);
          const double R = p_.tube_radius;
          const cv::Vec3d c = cam.center();
          const double tol = std::max(4, H / 40);
          double best_dt = -1.0, best_frac = 0.0;
          for (int step = 0; step <= 16; ++step) {
            const double dt = edges[i].contact * (0.8 + 0.03 * step);
            const double D = std::hypot(dt, R);
            const double az = edges[i].az + sd * std::asin(std::min(1.0, R / D));
            std::vector<double> pred(W, -1.0);   // lowest image row of the base, per column
            for (int k = 0; k < 1440; ++k) {
              const double t = k * CV_PI / 720.0;
              cv::Point2d px;
              if (cam.project({c[0] + D * std::cos(az) + R * std::cos(t),
                  c[1] + D * std::sin(az) + R * std::sin(t), 0.0}, px))
              {
                const int u = static_cast<int>(std::lround(px.x));
                if (u >= 0 && u < W) {
                  pred[u] = std::max(pred[u], px.y);
                }
              }
            }
            // Only columns where the circle is above the bottom of the image say something (below
            // it, the floor on the wrong side would agree too), and only if it is visibly curved:
            // far away the base of a tube looks as straight as the base of a riser.
            int n = 0, ok = 0;
            double lo = H, hi = 0.0;
            for (const auto & b : base) {
              if (pred[b.x] < 0.0 || pred[b.x] > H - 1.0 - tol) {
                continue;
              }
              ++n;
              ok += std::abs(b.y - pred[b.x]) <= tol ? 1 : 0;
              lo = std::min(lo, pred[b.x]);
              hi = std::max(hi, pred[b.x]);
            }
            const double frac = n > 0 ? static_cast<double>(ok) / n : 0.0;
            if (n >= std::max(5, W / 40) && hi - lo >= 2.0 * tol && frac >= 0.7 &&
              frac > best_frac)
            {
              best_frac = frac;
              best_dt = dt;
            }
          }
          return best_dt;
        };
      const double fit_left = circleFits(+1), fit_right = circleFits(-1);
      int side;
      bool base_in_view = false;
      double dt_fit = 0.0;
      if ((fit_left > 0.0) != (fit_right > 0.0)) {
        side = fit_left > 0.0 ? +1 : -1;
        dt_fit = std::max(fit_left, fit_right);
        base_in_view = true;
      } else {
        const bool on_left = tubeSide(+1), on_right = tubeSide(-1);
        if (on_left == on_right) {
          continue;   // neither, or cannot tell
        }
        side = on_left ? +1 : -1;
      }
      const double R = p_.tube_radius;
      double D;
      if (base_in_view) {
        D = std::hypot(dt_fit, R);   // tangent point from the base that fits
      } else if (realContact(edges[i], -side)) {
        D = std::hypot(edges[i].contact, R);   // the bottom of the side is a tangent point
      } else {
        // No contact in view (floor of the tube's colour, or below the image). The other side is
        // beyond the image border, so the tube is at least that wide: D <= R / sin(half).
        const cv::Vec3d b = cam.pixelToRay({side > 0 ? 0.0 : W - 1.0, edges[i].bottom_px.y});
        const double half_min = 0.5 * std::abs(std::atan2(b[1], b[0]) - edges[i].az);
        D = R / std::sin(std::max(half_min, 0.05));
        // If the tube reaches the bottom of the image, its front is closer than the bottom row.
        auto base = sideBase(side);
        int at_bottom = 0;
        for (const auto & q : base) {
          at_bottom += q.y >= H - 2 ? 1 : 0;
        }
        cv::Point2d xy;
        const double xm = 0.5 * (edges[i].bottom_px.x + (side > 0 ? 0.0 : W - 1.0));
        if (at_bottom > 0.5 * static_cast<double>(base.size()) &&
          cam.pixelToFloor({xm, H - 1.0}, xy))
        {
          D = std::min(D, std::hypot(xy.x - c[0], xy.y - c[1]) + R);
        }
      }
      const double az = edges[i].az + side * std::asin(std::min(1.0, R / D));
      if (inArea(az, D, R) && D < best) {
        best = D;
        single = static_cast<int>(i);
        single_side = side;
        best_az = az;
        best_D = D;
      }
    }
  }

  // 6. No edge at all and a vertical object across the whole image: the tube fills the view,
  // so it is straight ahead, within how much it overflows the field of view.
  bool fills = false;
  if (best_l < 0 && single < 0 && edges.empty() && p_.vertical_step_threshold > 0.0) {
    const auto cols = floorColumns(C.smooth, cam, p_.vertical_step_threshold,
        p_.vertical_drift_threshold);
    const int covered = static_cast<int>(std::count(cols.begin(), cols.end(), false));
    if (covered > 0.9 * W) {
      const cv::Vec3d ray = cam.pixelToRay({0.5 * (W - 1), 0.5 * (H - 1)});
      const cv::Vec3d left = cam.pixelToRay({0.0, 0.5 * (H - 1)});
      best_az = std::atan2(ray[1], ray[0]);
      const double half_fov = std::atan2(left[1], left[0]) - best_az;
      best_D = p_.tube_radius / std::sin(std::max(0.05, half_fov));   // farthest it can be
      fills = true;
    }
  }
  if (best_l < 0 && single < 0 && !fills) {
    return res;
  }
  res.detected = true;
  res.angle = std::atan2(c[1] + best_D * std::sin(best_az), c[0] + best_D * std::cos(best_az));
  auto pt = [](const cv::Point2d & p) {return cv::Point(cvRound(p.x), cvRound(p.y));};
  if (best_l >= 0) {
    const auto & L = edges[best_l];
    const auto & Rg = edges[best_r];
    res.angle_left = L.az;
    res.angle_right = Rg.az;
    res.contour = {pt(L.top_px), pt(Rg.top_px), pt(Rg.bottom_px), pt(L.bottom_px)};
    res.contact_px = 0.5 * (L.bottom_px + Rg.bottom_px);
  } else if (fills) {
    res.angle_left = res.angle_right = best_az;
    res.contour = {cv::Point(0, 0), cv::Point(W - 1, 0), cv::Point(W - 1, H - 1), cv::Point(0, H - 1)};
    res.contact_px = {0.5 * W, H - 1.0};
  } else {
    const auto & E = edges[single];
    res.angle_left = res.angle_right = E.az;
    const double border = single_side > 0 ? 0.0 : W - 1.0;
    res.contour = {pt(E.top_px), pt({border, E.top_px.y}), pt({border, E.bottom_px.y}),
      pt(E.bottom_px)};
    res.contact_px = E.bottom_px;
  }
  return res;
}

}  // namespace stair_climber_vision
