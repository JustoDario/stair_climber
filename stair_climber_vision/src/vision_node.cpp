// stair_vision_node: from the camera image, publishes
//   - the angle between the robot's forward axis and the perpendicular to the stairs, and
//   - the bearing of the obstacle (tube),
// both in base_link (REP-103), in radians, positive to the left. NaN means "not detected".
// Both depend on the posture of base_link over the floor (base.*). The robot rests in two
// postures, so the same image can also be measured with a second one (alt_posture.*) and
// published on other topics. base.* and alt_posture.* can be changed while the node runs.

#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <opencv2/imgproc.hpp>

#include "cv_bridge/cv_bridge.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "std_msgs/msg/float64.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

#if __has_include("tf2_ros/buffer.hpp")
#include "tf2_ros/buffer.hpp"
#include "tf2_ros/transform_listener.hpp"
#else
#include "tf2_ros/buffer.h"
#include "tf2_ros/transform_listener.h"
#endif

#include "stair_climber_vision/camera_model.hpp"
#include "stair_climber_vision/obstacle_detector.hpp"
#include "stair_climber_vision/stair_detector.hpp"

namespace stair_climber_vision
{

using std_msgs::msg::Float64;
using std_msgs::msg::Float64MultiArray;

class StairVisionNode : public rclcpp::Node
{
public:
  explicit StairVisionNode(const rclcpp::NodeOptions & options = rclcpp::NodeOptions())
  : Node("stair_vision_node", options)
  {
    // Topics
    const auto image_topic = declare_parameter("image_topic", "/camera/image_raw");
    const auto info_topic = declare_parameter("camera_info_topic", "/camera/camera_info");
    const auto stairs_topic = declare_parameter("stairs_angle_topic", "/vision/stairs/angle");
    const auto obstacle_topic =
      declare_parameter("obstacle_angle_topic", "/vision/obstacle/angle");
    const auto debug_topic = declare_parameter("debug_image_topic", "/vision/debug_image");
    const auto quality_topic =
      declare_parameter("stairs_quality_topic", "/vision/stairs/quality");

    // Camera pose
    base_frame_ = declare_parameter("base_frame", "base_link");
    use_tf_ = declare_parameter("use_tf", true);
    tf_frame_is_optical_ = declare_parameter("tf_frame_is_optical", true);
    cam_xyz_ = declare_parameter("camera.xyz", std::vector<double>{0.10, 0.0, 0.10});
    cam_rpy_ = declare_parameter("camera.rpy", std::vector<double>{0.0, 0.26, 0.0});
    floor_z_ = declare_parameter("floor_z", 0.0);
    // Posture of base_link over the floor. Main one, and optionally a second one measured on
    // the same image (the robot rests nose down or nose up with the same joint angles).
    postures_.resize(1);
    postures_[0].height = declare_parameter("base.height", 0.0);
    postures_[0].pitch = declare_parameter("base.pitch", 0.0);
    postures_[0].roll = declare_parameter("base.roll", 0.0);
    const bool alt = declare_parameter("alt_posture.enabled", false);
    Posture alt_posture;
    alt_posture.height = declare_parameter("alt_posture.height", 0.0);
    alt_posture.pitch = declare_parameter("alt_posture.pitch", 0.0);
    alt_posture.roll = declare_parameter("alt_posture.roll", 0.0);
    const auto alt_stairs_topic =
      declare_parameter("alt_posture.stairs_angle_topic", "/vision/nose_up/stairs/angle");
    const auto alt_obstacle_topic =
      declare_parameter("alt_posture.obstacle_angle_topic", "/vision/nose_up/obstacle/angle");
    const auto alt_quality_topic =
      declare_parameter("alt_posture.stairs_quality_topic", "/vision/nose_up/stairs/quality");
    const auto alt_debug_topic =
      declare_parameter("alt_posture.debug_image_topic", "/vision/nose_up/debug_image");
    if (alt) {
      postures_.push_back(alt_posture);
    }
    hfov_ = declare_parameter("camera.hfov", 0.9337);   // RPi camera v1.3: 53.50 deg

    // Processing
    work_width_ = declare_parameter("processing.width", 320);
    every_n_ = std::max<int64_t>(1, declare_parameter("processing.every_n", 1));
    smoothing_ = declare_parameter("processing.smoothing", 0.5);
    max_missed_ = declare_parameter("processing.max_missed", 3);

    publish_debug_ = declare_parameter("publish_debug", true);
    stairs_enabled_ = declare_parameter("stairs.enabled", true);
    obstacle_enabled_ = declare_parameter("obstacle.enabled", true);

    StairParams sp;
    sp.blur_kernel = declare_parameter("stairs.blur_kernel", sp.blur_kernel);
    sp.canny_low = declare_parameter("stairs.canny_low", sp.canny_low);
    sp.canny_high = declare_parameter("stairs.canny_high", sp.canny_high);
    sp.hough_threshold = declare_parameter("stairs.hough_threshold", sp.hough_threshold);
    sp.hough_min_length = declare_parameter("stairs.hough_min_length", sp.hough_min_length);
    sp.hough_max_gap = declare_parameter("stairs.hough_max_gap", sp.hough_max_gap);
    sp.max_image_tilt = declare_parameter("stairs.max_image_tilt", sp.max_image_tilt);
    sp.horizon_margin = declare_parameter("stairs.horizon_margin", sp.horizon_margin);
    sp.min_plane_tilt = declare_parameter("stairs.min_plane_tilt", sp.min_plane_tilt);
    sp.max_floor_distance =
      declare_parameter("stairs.max_floor_distance", sp.max_floor_distance);
    sp.max_angle = declare_parameter("stairs.max_angle", sp.max_angle);
    sp.cluster_tolerance = declare_parameter("stairs.cluster_tolerance", sp.cluster_tolerance);
    sp.min_support = declare_parameter("stairs.min_support", sp.min_support);
    sp.max_spread = declare_parameter("stairs.max_spread", sp.max_spread);
    stairs_.setParams(sp);

    ObstacleParams op;
    op.method = declare_parameter("obstacle.method", op.method);
    op.floor_sample_height =
      declare_parameter("obstacle.floor_sample_height", op.floor_sample_height);
    op.floor_sample_width =
      declare_parameter("obstacle.floor_sample_width", op.floor_sample_width);
    op.floor_lab = declare_parameter("obstacle.floor_lab", std::vector<double>{0.0});
    if (op.floor_lab.size() != 3) {
      op.floor_lab.clear();   // auto
    }
    op.vertical_step_threshold =
      declare_parameter("obstacle.vertical_step_threshold", op.vertical_step_threshold);
    op.vertical_drift_threshold =
      declare_parameter("obstacle.vertical_drift_threshold", op.vertical_drift_threshold);
    op.chroma_threshold = declare_parameter("obstacle.chroma_threshold", op.chroma_threshold);
    op.bright_threshold = declare_parameter("obstacle.bright_threshold", op.bright_threshold);
    op.dark_threshold = declare_parameter("obstacle.dark_threshold", op.dark_threshold);
    const auto lo = declare_parameter("obstacle.hsv_low", std::vector<int64_t>{5, 100, 80});
    const auto hi = declare_parameter("obstacle.hsv_high", std::vector<int64_t>{25, 255, 255});
    if (lo.size() == 3 && hi.size() == 3) {
      op.hsv_low = cv::Scalar(lo[0], lo[1], lo[2]);
      op.hsv_high = cv::Scalar(hi[0], hi[1], hi[2]);
    }
    op.hsv_background = declare_parameter("obstacle.hsv_background", op.hsv_background);
    op.morph_kernel = declare_parameter("obstacle.morph_kernel", op.morph_kernel);
    op.require_vertical = declare_parameter("obstacle.require_vertical", op.require_vertical);
    op.min_area = declare_parameter("obstacle.min_area", op.min_area);
    op.max_distance = declare_parameter("obstacle.max_distance", op.max_distance);
    op.stair_margin = declare_parameter("obstacle.stair_margin", op.stair_margin);
    op.tube_radius = declare_parameter("obstacle.tube_radius", op.tube_radius);
    op.max_base_length = declare_parameter("obstacle.max_base_length", op.max_base_length);
    op.straight_base_tolerance =
      declare_parameter("obstacle.straight_base_tolerance", op.straight_base_tolerance);
    op.edge_canny_low = declare_parameter("obstacle.edge_canny_low", op.edge_canny_low);
    op.edge_canny_high = declare_parameter("obstacle.edge_canny_high", op.edge_canny_high);
    op.edge_min_length = declare_parameter("obstacle.edge_min_length", op.edge_min_length);
    op.edge_max_gap = declare_parameter("obstacle.edge_max_gap", op.edge_max_gap);
    op.edge_vertical_tolerance =
      declare_parameter("obstacle.edge_vertical_tolerance", op.edge_vertical_tolerance);
    if (op.method != "floor_contrast" && op.method != "color" && op.method != "vertical_edges") {
      RCLCPP_WARN(get_logger(), "Unknown obstacle.method '%s', using floor_contrast",
        op.method.c_str());
      op.method = "floor_contrast";
    }
    obstacle_.setParams(op);

    if (cam_xyz_.size() != 3 || cam_rpy_.size() != 3) {
      throw std::invalid_argument("camera.xyz and camera.rpy need 3 values");
    }

    if (use_tf_) {
      tf_buffer_ = std::make_unique<tf2_ros::Buffer>(get_clock());
      tf_listener_ = std::make_shared<tf2_ros::TransformListener>(*tf_buffer_);
    }

    auto advertise = [this](Posture & p, const std::string & st, const std::string & ob,
        const std::string & q, const std::string & dbg) {
        p.stairs_pub = create_publisher<Float64>(st, 10);
        p.obstacle_pub = create_publisher<Float64>(ob, 10);
        p.quality_pub = create_publisher<Float64MultiArray>(q, 10);
        if (publish_debug_) {
          p.debug_pub = create_publisher<sensor_msgs::msg::Image>(dbg, rclcpp::SensorDataQoS());
        }
      };
    advertise(postures_[0], stairs_topic, obstacle_topic, quality_topic, debug_topic);
    if (alt) {
      advertise(postures_[1], alt_stairs_topic, alt_obstacle_topic, alt_quality_topic,
        alt_debug_topic);
    }

    // The posture can be set while running (e.g. by the behaviour node or an IMU driver).
    param_cb_ = add_on_set_parameters_callback(
      [this](const std::vector<rclcpp::Parameter> & params) {
        rcl_interfaces::msg::SetParametersResult result;
        result.successful = true;
        for (const auto & prm : params) {
          const auto & n = prm.get_name();
          const bool is_base = n.rfind("base.", 0) == 0;
          const bool is_alt = n.rfind("alt_posture.", 0) == 0;
          const std::string field = is_base ? n.substr(5) : is_alt ? n.substr(12) : "";
          if (field != "height" && field != "pitch" && field != "roll") {
            continue;
          }
          if (is_alt && postures_.size() < 2) {
            continue;   // stored, used only if the node is restarted with alt_posture.enabled
          }
          Posture & p = postures_[is_base ? 0 : 1];
          const double v = prm.as_double();
          (field == "height" ? p.height : field == "pitch" ? p.pitch : p.roll) = v;
          p.reset();
          RCLCPP_INFO(get_logger(), "%s = %.4f", n.c_str(), v);
        }
        return result;
      });
    info_sub_ = create_subscription<sensor_msgs::msg::CameraInfo>(
      info_topic, rclcpp::SensorDataQoS(),
      [this](sensor_msgs::msg::CameraInfo::ConstSharedPtr msg) {
        std::lock_guard<std::mutex> lock(info_mutex_);
        info_ = msg;
      });
    image_sub_ = create_subscription<sensor_msgs::msg::Image>(
      image_topic, rclcpp::SensorDataQoS(),
      [this](sensor_msgs::msg::Image::ConstSharedPtr msg) {onImage(msg);});

    RCLCPP_INFO(
      get_logger(), "Listening on %s; publishing %s and %s (rad, base_link, + = left)%s",
      image_topic.c_str(), stairs_topic.c_str(), obstacle_topic.c_str(),
      alt ? (", and the same for the second posture on " + alt_stairs_topic + " and " +
      alt_obstacle_topic).c_str() : "");
  }

private:
  struct Filter
  {
    std::optional<double> value;
    int missed = 0;
  };

  // One posture of base_link over the floor, with its own camera model, filters and topics.
  struct Posture
  {
    double height = 0.0, pitch = 0.0, roll = 0.0;
    CameraModel full, cam;   // camera at the image resolution and at the working resolution
    bool cached = false;
    Filter stairs_filter, obstacle_filter;
    rclcpp::Publisher<Float64>::SharedPtr stairs_pub, obstacle_pub;
    rclcpp::Publisher<Float64MultiArray>::SharedPtr quality_pub;
    rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr debug_pub;

    // After a posture change: forget the camera and the filtered values.
    void reset()
    {
      cached = false;
      stairs_filter = Filter();
      obstacle_filter = Filter();
    }
  };

  // Low-pass filter that forgets the value after `max_missed` frames without detection.
  double filter(Filter & f, bool detected, double x)
  {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (!detected) {
      if (++f.missed > max_missed_) {
        f.value.reset();
      }
      return nan;
    }
    f.missed = 0;
    if (!f.value) {
      f.value = x;
    } else {
      *f.value += smoothing_ * wrapAngle(x - *f.value);
    }
    return *f.value;
  }

  // Intrinsics and pose of the camera in base_frame (R: optical -> base, t).
  void cameraInBase(
    const sensor_msgs::msg::Image & img, CameraModel & cam, cv::Matx33d & R_out,
    cv::Vec3d & t_out)
  {
    sensor_msgs::msg::CameraInfo::ConstSharedPtr info;
    {
      std::lock_guard<std::mutex> lock(info_mutex_);
      info = info_;
    }
    const int w = static_cast<int>(img.width), h = static_cast<int>(img.height);
    if (info && info->k[0] > 0.0 && static_cast<int>(info->width) == w) {
      cv::Matx33d K;
      for (int i = 0; i < 9; ++i) {
        K.val[i] = info->k[i];
      }
      cv::Mat D(1, static_cast<int>(info->d.size()), CV_64F);
      for (size_t i = 0; i < info->d.size(); ++i) {
        D.at<double>(0, static_cast<int>(i)) = info->d[i];
      }
      cam.setIntrinsics(K, info->d.empty() ? cv::Mat() : D, w, h);
    } else {
      if (!warned_no_info_) {
        RCLCPP_WARN(get_logger(), "No camera_info yet: using camera.hfov = %.3f rad", hfov_);
        warned_no_info_ = true;
      }
      cam.setIntrinsicsFromHfov(hfov_, w, h);
    }

    cv::Matx33d R = CameraModel::opticalRotationFromRpy(cam_rpy_[0], cam_rpy_[1], cam_rpy_[2]);
    cv::Vec3d t(cam_xyz_[0], cam_xyz_[1], cam_xyz_[2]);
    if (use_tf_) {
      try {
        const auto tf = tf_buffer_->lookupTransform(
          base_frame_, img.header.frame_id, tf2::TimePointZero,
          tf2::durationFromSec(0.0));
        const auto & q = tf.transform.rotation;
        const double xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        const double xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        const double wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        R = cv::Matx33d(
          1 - 2 * (yy + zz), 2 * (xy - wz), 2 * (xz + wy),
          2 * (xy + wz), 1 - 2 * (xx + zz), 2 * (yz - wx),
          2 * (xz - wy), 2 * (yz + wx), 1 - 2 * (xx + yy));
        if (!tf_frame_is_optical_) {
          R = R * CameraModel::linkFromOptical();
        }
        t = {tf.transform.translation.x, tf.transform.translation.y,
          tf.transform.translation.z};
        warned_tf_ = false;
      } catch (const std::exception & e) {
        if (!warned_tf_) {
          RCLCPP_WARN(get_logger(), "No TF %s -> '%s' (%s): using camera.xyz/rpy",
            base_frame_.c_str(), img.header.frame_id.c_str(), e.what());
          warned_tf_ = true;
        }
      }
    }
    R_out = R;
    t_out = t;
  }

  // base_frame over the floor in posture `p`: the detectors work in a frame with the same
  // origin x/y and yaw as base_frame but level, so the floor is the plane z = floor_z.
  CameraModel inPosture(
    const CameraModel & intrinsics, const cv::Matx33d & R, const cv::Vec3d & t,
    const Posture & p) const
  {
    const double cp = std::cos(p.pitch), sp = std::sin(p.pitch);
    const double cr = std::cos(p.roll), sr = std::sin(p.roll);
    const cv::Matx33d Ry(cp, 0, sp, 0, 1, 0, -sp, 0, cp);
    const cv::Matx33d Rx(1, 0, 0, 0, cr, -sr, 0, sr, cr);
    const cv::Matx33d R_level = Ry * Rx;
    CameraModel cam = intrinsics;
    cam.setExtrinsics(R_level * R, R_level * t + cv::Vec3d(0.0, 0.0, p.height));
    cam.setFloorZ(floor_z_);
    return cam;
  }

  void onImage(const sensor_msgs::msg::Image::ConstSharedPtr & msg)
  {
    if ((frame_count_++ % every_n_) != 0) {
      return;
    }
    cv_bridge::CvImageConstPtr cv_img;
    try {
      cv_img = cv_bridge::toCvShare(msg, "bgr8");
    } catch (const std::exception & e) {
      RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), 5000, "cv_bridge: %s", e.what());
      return;
    }

    CameraModel intrinsics;
    cv::Matx33d R;
    cv::Vec3d t;
    cameraInBase(*msg, intrinsics, R, t);
    for (auto & p : postures_) {
      const CameraModel full = inPosture(intrinsics, R, t, p);
      if (!p.cached || !sameModel(full, p.full)) {
        // Rebuild the scaled model only when something changed (keeps the floor-map cache).
        const double s = (work_width_ > 0 && work_width_ < full.width()) ?
          static_cast<double>(work_width_) / full.width() : 1.0;
        p.full = full;
        p.cam = full.scaled(s);
        p.cached = true;
      }
    }

    const CameraModel & work = postures_[0].cam;
    cv::Mat bgr;
    if (work.width() != cv_img->image.cols) {
      cv::resize(cv_img->image, bgr, cv::Size(work.width(), work.height()), 0, 0, cv::INTER_AREA);
    } else {
      bgr = cv_img->image;
    }
    cv::Mat gray;
    cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);
    // Edge segments do not depend on the posture: extract them once.
    std::vector<cv::Vec4f> segments;
    if (stairs_enabled_) {
      segments = stairs_.extractSegments(gray);
    }

    ObstacleCache obstacle_cache;   // shared by the postures, for this image only
    for (auto & p : postures_) {
      StairResult sres;
      if (stairs_enabled_) {
        sres = stairs_.fromSegments(segments, p.cam, gray.cols);
      }
      ObstacleResult ores;
      if (obstacle_enabled_) {
        ores = obstacle_.detect(bgr, p.cam, &sres, &obstacle_cache);
      }

      Float64 out;
      out.data = filter(p.stairs_filter, sres.detected, sres.angle);
      const double stairs_out = out.data;
      if (stairs_enabled_) {
        p.stairs_pub->publish(out);
        Float64MultiArray q;
        q.layout.dim.resize(1);
        q.layout.dim[0].label = "spread_rad,support,inlier_fraction,inliers,candidates";
        q.layout.dim[0].size = 5;
        q.layout.dim[0].stride = 5;
        q.data = {sres.spread, sres.support, sres.inlier_fraction,
          static_cast<double>(sres.num_inliers), static_cast<double>(sres.num_candidates)};
        p.quality_pub->publish(q);
      }
      out.data = filter(p.obstacle_filter, ores.detected, ores.angle);
      const double obstacle_out = out.data;
      if (obstacle_enabled_) {
        p.obstacle_pub->publish(out);
      }

      if (p.debug_pub && p.debug_pub->get_subscription_count() > 0) {
        publishDebug(*p.debug_pub, msg->header, bgr, sres, ores, stairs_out, obstacle_out);
      }
    }
  }

  static bool sameModel(const CameraModel & m, const CameraModel & o)
  {
    return m.width() == o.width() && m.height() == o.height() &&
           m.K() == o.K() && m.center() == o.center() &&
           m.floorZ() == o.floorZ() && extrinsicsEqual(m, o);
  }

  static bool extrinsicsEqual(const CameraModel & a, const CameraModel & b)
  {
    // Compare the ray through the image centre and a corner: cheap check of the rotation.
    const cv::Point2d c(a.width() / 2.0, a.height() / 2.0), k(0.0, 0.0);
    return cv::norm(a.pixelToRay(c) - b.pixelToRay(c)) < 1e-9 &&
           cv::norm(a.pixelToRay(k) - b.pixelToRay(k)) < 1e-9;
  }

  void publishDebug(
    rclcpp::Publisher<sensor_msgs::msg::Image> & pub, const std_msgs::msg::Header & header, const cv::Mat & bgr, const StairResult & s,
    const ObstacleResult & o, double stairs_angle, double obstacle_angle)
  {
    cv::Mat dbg = bgr.clone();
    if (!o.mask.empty()) {
      cv::Mat tint(dbg.size(), dbg.type(), cv::Scalar(255, 0, 255));
      cv::Mat blended;
      cv::addWeighted(dbg, 0.7, tint, 0.3, 0.0, blended);
      blended.copyTo(dbg, o.mask);
    }
    for (const auto & l : s.segments) {
      cv::line(dbg, {int(l[0]), int(l[1])}, {int(l[2]), int(l[3])}, {128, 128, 128}, 1);
    }
    for (const auto & l : s.inliers) {
      cv::line(dbg, {int(l[0]), int(l[1])}, {int(l[2]), int(l[3])}, {0, 255, 0}, 2);
    }
    if (s.has_distance) {
      const auto & l = s.base_segment;
      cv::line(dbg, {int(l[0]), int(l[1])}, {int(l[2]), int(l[3])}, {0, 0, 255}, 2);
    }
    if (o.detected) {
      cv::polylines(dbg, std::vector<std::vector<cv::Point>>{o.contour}, true, {0, 255, 255}, 2);
      cv::circle(dbg, o.contact_px, 4, {0, 0, 255}, -1);
    }
    auto deg = [](double a) {return std::isnan(a) ? std::string("--") :
             cv::format("%+.1f", a * 180.0 / M_PI);};
    const double fs = std::max(0.35, dbg.cols / 800.0);
    cv::putText(dbg, "stairs " + deg(stairs_angle) + " deg",
      {5, int(18 * fs / 0.4)}, cv::FONT_HERSHEY_SIMPLEX, fs, {0, 255, 0}, 1, cv::LINE_AA);
    cv::putText(dbg, "obstacle " + deg(obstacle_angle) + " deg",
      {5, int(36 * fs / 0.4)}, cv::FONT_HERSHEY_SIMPLEX, fs, {0, 255, 255}, 1, cv::LINE_AA);
    pub.publish(*cv_bridge::CvImage(header, "bgr8", dbg).toImageMsg());
  }

  // Parameters
  std::string base_frame_;
  bool use_tf_ = true;
  bool tf_frame_is_optical_ = true;
  std::vector<double> cam_xyz_, cam_rpy_;
  double floor_z_ = 0.0;
  double hfov_ = 0.9337;
  int64_t work_width_ = 320;
  int64_t every_n_ = 1;
  double smoothing_ = 0.5;
  int64_t max_missed_ = 3;
  bool publish_debug_ = true;
  bool stairs_enabled_ = true;
  bool obstacle_enabled_ = true;

  // State
  StairDetector stairs_;
  ObstacleDetector obstacle_;
  std::vector<Posture> postures_;
  OnSetParametersCallbackHandle::SharedPtr param_cb_;
  uint64_t frame_count_ = 0;
  bool warned_no_info_ = false;
  bool warned_tf_ = false;
  std::mutex info_mutex_;
  sensor_msgs::msg::CameraInfo::ConstSharedPtr info_;

  std::unique_ptr<tf2_ros::Buffer> tf_buffer_;
  std::shared_ptr<tf2_ros::TransformListener> tf_listener_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr info_sub_;
};

}  // namespace stair_climber_vision

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<stair_climber_vision::StairVisionNode>());
  rclcpp::shutdown();
  return 0;
}
