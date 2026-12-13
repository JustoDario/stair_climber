// HC-SR04 in simulation: turns the ray grid of the Gazebo sensor into the same sensor_msgs/Range that the real
// node (stair_climber_sensors, hc_sr04) publishes on /front_distance, so the high-level nodes cannot tell them
// apart.
//
// Model of one measurement (one point cloud of the Gazebo sensor, 15 Hz):
//  1. Only rays inside the 15 deg cone of the datasheet count.
//  2. A ray gives an echo only if it hits the surface close to its normal (max_incidence_deg). The normal of each
//     hit is estimated from the hits of its neighbour rays in the grid. A smooth surface at a grazing angle (the
//     floor) reflects the sound away and gives no echo; if the normal cannot be estimated, there is no echo either.
//  3. The first echo wins: the distance is the minimum of the accepted rays, plus Gaussian noise.
//  4. Same output as the real node: < min_range -> -inf, no echo within max_range -> +inf, median of the last
//     median_window measurements.
// The real node does not publish when the sensor does not answer; the simulated sensor always answers.

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/point_cloud2.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "sensor_msgs/point_cloud2_iterator.hpp"

namespace
{
struct Vec
{
  double x{0.0}, y{0.0}, z{0.0};
};

Vec sub(const Vec & a, const Vec & b) {return {a.x - b.x, a.y - b.y, a.z - b.z};}
Vec cross(const Vec & a, const Vec & b)
{
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
double dot(const Vec & a, const Vec & b) {return a.x * b.x + a.y * b.y + a.z * b.z;}
double norm(const Vec & a) {return std::sqrt(dot(a, a));}
}  // namespace

class HcSr04Sim : public rclcpp::Node
{
public:
  HcSr04Sim()
  : Node("hc_sr04_sim"), rng_(std::random_device{}())
  {
    frame_id_ = declare_parameter<std::string>("frame_id", "ultrasonic_link");
    fov_ = declare_parameter<double>("field_of_view", 0.2618);
    min_range_ = declare_parameter<double>("min_range", 0.02);
    max_range_ = declare_parameter<double>("max_range", 4.0);
    window_ = static_cast<size_t>(std::max<int64_t>(1, declare_parameter<int64_t>("median_window", 5)));
    cos_max_incidence_ = std::cos(declare_parameter<double>("max_incidence_deg", 35.0) * M_PI / 180.0);
    noise_ = std::normal_distribution<double>(0.0, declare_parameter<double>("noise_stddev", 0.003));
    const auto input = declare_parameter<std::string>("input_topic", "ultrasonic/sim_points");
    const auto output = declare_parameter<std::string>("output_topic", "front_distance");

    pub_ = create_publisher<sensor_msgs::msg::Range>(output, 10);
    sub_ = create_subscription<sensor_msgs::msg::PointCloud2>(
      input, rclcpp::SensorDataQoS(),
      [this](const sensor_msgs::msg::PointCloud2 & cloud) {on_cloud(cloud);});
  }

private:
  void on_cloud(const sensor_msgs::msg::PointCloud2 & cloud)
  {
    const size_t w = cloud.width, h = cloud.height, n = w * h;
    if (n == 0) {
      return;
    }
    std::vector<Vec> p(n);
    std::vector<bool> hit(n, false);
    sensor_msgs::PointCloud2ConstIterator<float> ix(cloud, "x"), iy(cloud, "y"), iz(cloud, "z");
    for (size_t i = 0; i < n; ++i, ++ix, ++iy, ++iz) {
      p[i] = {*ix, *iy, *iz};
      const double r = norm(p[i]);
      hit[i] = std::isfinite(r) && r > 1e-6 && r < max_range_;
    }

    double best = std::numeric_limits<double>::infinity();
    for (size_t row = 0; row < h; ++row) {
      for (size_t col = 0; col < w; ++col) {
        const size_t i = row * w + col;
        if (!hit[i]) {
          continue;
        }
        const double r = norm(p[i]);
        if (p[i].x / r < std::cos(fov_ / 2.0)) {
          continue;  // outside the cone
        }
        Vec normal;
        if (!estimate_normal(p, hit, w, h, row, col, normal)) {
          continue;
        }
        // Incidence: angle between the ray (sensor -> hit) and the surface normal.
        if (std::abs(dot(normal, p[i])) / (norm(normal) * r) < cos_max_incidence_) {
          continue;
        }
        best = std::min(best, r);
      }
    }

    double meas = best;
    if (std::isfinite(meas)) {
      meas += noise_(rng_);
      if (meas < min_range_) {
        meas = -std::numeric_limits<double>::infinity();
      }
    }
    history_.push_back(meas);
    while (history_.size() > window_) {
      history_.pop_front();
    }
    std::vector<double> sorted(history_.begin(), history_.end());
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());

    sensor_msgs::msg::Range msg;
    msg.header.stamp = cloud.header.stamp;
    msg.header.frame_id = frame_id_;
    msg.radiation_type = sensor_msgs::msg::Range::ULTRASOUND;
    msg.field_of_view = static_cast<float>(fov_);
    msg.min_range = static_cast<float>(min_range_);
    msg.max_range = static_cast<float>(max_range_);
    msg.range = static_cast<float>(sorted[sorted.size() / 2]);
    msg.variance = 0.0f;  // same as the real node: unknown
    pub_->publish(msg);
  }

  // Normal from one horizontal and one vertical neighbour that lie on the same surface (their gap is small
  // compared with the range). Returns false if there is no such pair.
  bool estimate_normal(
    const std::vector<Vec> & p, const std::vector<bool> & hit, size_t w, size_t h, size_t row, size_t col,
    Vec & normal) const
  {
    const size_t i = row * w + col;
    const double max_gap = 0.25 * norm(p[i]) + 0.005;
    auto neighbour = [&](size_t j, Vec & d) {
        if (!hit[j]) {
          return false;
        }
        d = sub(p[j], p[i]);
        return norm(d) < max_gap;
      };
    Vec dh, dv;
    const bool ok_h = (col + 1 < w && neighbour(i + 1, dh)) || (col > 0 && neighbour(i - 1, dh));
    const bool ok_v = (row + 1 < h && neighbour(i + w, dv)) || (row > 0 && neighbour(i - w, dv));
    if (!ok_h || !ok_v) {
      return false;
    }
    normal = cross(dh, dv);
    return norm(normal) > 1e-12;
  }

  std::string frame_id_;
  double fov_, min_range_, max_range_, cos_max_incidence_;
  size_t window_;
  std::mt19937 rng_;
  std::normal_distribution<double> noise_;
  std::deque<double> history_;
  rclcpp::Publisher<sensor_msgs::msg::Range>::SharedPtr pub_;
  rclcpp::Subscription<sensor_msgs::msg::PointCloud2>::SharedPtr sub_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<HcSr04Sim>());
  rclcpp::shutdown();
  return 0;
}
