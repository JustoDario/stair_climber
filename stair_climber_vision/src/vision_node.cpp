// stair_vision_node: from the camera image, publishes
//   - the angle between the robot's forward axis and the perpendicular to the stairs, and
//   - the bearing of the obstacle (tube),
// both in base_link (REP-103), in radians, positive to the left. NaN means "not detected".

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

    // Camera pose
    base_frame_ = declare_parameter("base_frame", "base_link");
    use_tf_ = declare_parameter("use_tf", true);
    tf_frame_is_optical_ = declare_parameter("tf_frame_is_optical", true);
    cam_xyz_ = declare_parameter("camera.xyz", std::vector<double>{0.10, 0.0, 0.10});
    cam_rpy_ = declare_parameter("camera.rpy", std::vector<double>{0.0, 0.26, 0.0});
    floor_z_ = declare_parameter("floor_z", 0.0);
    base_height_ = declare_parameter("base.height", 0.0);
    base_pitch_ = declare_parameter("base.pitch", 0.0);
    base_roll_ = declare_parameter("base.roll", 0.0);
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
    op.morph_kernel = declare_parameter("obstacle.morph_kernel", op.morph_kernel);
    op.require_vertical = declare_parameter("obstacle.require_vertical", op.require_vertical);
    op.min_area = declare_parameter("obstacle.min_area", op.min_area);
    op.max_distance = declare_parameter("obstacle.max_distance", op.max_distance);
    op.stair_margin = declare_parameter("obstacle.stair_margin", op.stair_margin);
    op.tube_radius = declare_parameter("obstacle.tube_radius", op.tube_radius);
    if (op.method != "floor_contrast" && op.method != "color") {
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

    stairs_pub_ = create_publisher<Float64>(stairs_topic, 10);
    obstacle_pub_ = create_publisher<Float64>(obstacle_topic, 10);
    if (publish_debug_) {
      debug_pub_ = create_publisher<sensor_msgs::msg::Image>(debug_topic, rclcpp::SensorDataQoS());
    }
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
      get_logger(), "Listening on %s; publishing %s and %s (rad, base_link, + = left)",
      image_topic.c_str(), stairs_topic.c_str(), obstacle_topic.c_str());
  }

private:
  struct Filter
  {
    std::optional<double> value;
    int missed = 0;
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

  bool updateCamera(const sensor_msgs::msg::Image & img, CameraModel & cam)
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
    // base_frame over the floor: the detectors work in a frame with the same origin x/y and
    // yaw as base_frame but level, so the floor is the plane z = floor_z.
    const double cp = std::cos(base_pitch_), sp = std::sin(base_pitch_);
    const double cr = std::cos(base_roll_), sr = std::sin(base_roll_);
    const cv::Matx33d Ry(cp, 0, sp, 0, 1, 0, -sp, 0, cp);
    const cv::Matx33d Rx(1, 0, 0, 0, cr, -sr, 0, sr, cr);
    const cv::Matx33d R_level = Ry * Rx;
    cam.setExtrinsics(R_level * R, R_level * t + cv::Vec3d(0.0, 0.0, base_height_));
    cam.setFloorZ(floor_z_);
    return true;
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

    CameraModel full;
    updateCamera(*msg, full);
    if (!same_camera_ || !sameModel(full)) {
      // Rebuild the scaled model only when something changed (keeps the floor-map cache).
      const double s = (work_width_ > 0 && work_width_ < full.width()) ?
        static_cast<double>(work_width_) / full.width() : 1.0;
      cam_full_ = full;
      cam_ = full.scaled(s);
      same_camera_ = true;
    }

    cv::Mat bgr;
    if (cam_.width() != cv_img->image.cols) {
      cv::resize(cv_img->image, bgr, cv::Size(cam_.width(), cam_.height()), 0, 0, cv::INTER_AREA);
    } else {
      bgr = cv_img->image;
    }
    cv::Mat gray;
    cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);

    StairResult sres;
    if (stairs_enabled_) {
      sres = stairs_.detect(gray, cam_);
    }
    ObstacleResult ores;
    if (obstacle_enabled_) {
      ores = obstacle_.detect(bgr, cam_, &sres);
    }

    Float64 out;
    out.data = filter(stairs_filter_, sres.detected, sres.angle);
    if (stairs_enabled_) {
      stairs_pub_->publish(out);
    }
    const double stairs_out = out.data;
    out.data = filter(obstacle_filter_, ores.detected, ores.angle);
    if (obstacle_enabled_) {
      obstacle_pub_->publish(out);
    }
    const double obstacle_out = out.data;

    if (publish_debug_ && debug_pub_->get_subscription_count() > 0) {
      publishDebug(msg->header, bgr, sres, ores, stairs_out, obstacle_out);
    }
  }

  bool sameModel(const CameraModel & m) const
  {
    return m.width() == cam_full_.width() && m.height() == cam_full_.height() &&
           m.K() == cam_full_.K() && m.center() == cam_full_.center() &&
           m.floorZ() == cam_full_.floorZ() && extrinsicsEqual(m, cam_full_);
  }

  static bool extrinsicsEqual(const CameraModel & a, const CameraModel & b)
  {
    // Compare the ray through the image centre and a corner: cheap check of the rotation.
    const cv::Point2d c(a.width() / 2.0, a.height() / 2.0), k(0.0, 0.0);
    return cv::norm(a.pixelToRay(c) - b.pixelToRay(c)) < 1e-9 &&
           cv::norm(a.pixelToRay(k) - b.pixelToRay(k)) < 1e-9;
  }

  void publishDebug(
    const std_msgs::msg::Header & header, const cv::Mat & bgr, const StairResult & s,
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
    debug_pub_->publish(*cv_bridge::CvImage(header, "bgr8", dbg).toImageMsg());
  }

  // Parameters
  std::string base_frame_;
  bool use_tf_ = true;
  bool tf_frame_is_optical_ = true;
  std::vector<double> cam_xyz_, cam_rpy_;
  double floor_z_ = 0.0;
  double base_height_ = 0.0;
  double base_pitch_ = 0.0;
  double base_roll_ = 0.0;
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
  CameraModel cam_full_, cam_;
  bool same_camera_ = false;
  Filter stairs_filter_, obstacle_filter_;
  uint64_t frame_count_ = 0;
  bool warned_no_info_ = false;
  bool warned_tf_ = false;
  std::mutex info_mutex_;
  sensor_msgs::msg::CameraInfo::ConstSharedPtr info_;

  std::unique_ptr<tf2_ros::Buffer> tf_buffer_;
  std::shared_ptr<tf2_ros::TransformListener> tf_listener_;
  rclcpp::Publisher<Float64>::SharedPtr stairs_pub_, obstacle_pub_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr debug_pub_;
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
