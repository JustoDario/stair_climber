// Obstacle detector (see obstacle_detector.hpp and README.md).
#include "stair_climber_vision/obstacle_detector.hpp"

#include <algorithm>
#include <cmath>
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
// the radius where a tube's base would look clearly curved in the image (close to the camera;
// far away it looks straight too). Columns whose bottom is the bottom of the image are left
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
  if (*q > tol_px) {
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
  return std::abs(p0.y - p1.y) > 3.0 * tol_px;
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
    if (straightBase(contours[i], cam, W, H, p_.max_base_length, p_.tube_radius,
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

}  // namespace stair_climber_vision
