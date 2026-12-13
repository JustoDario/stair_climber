// Pure helpers for the HC-SR04 node: no GPIO and no ROS, so they can be unit tested anywhere.
#ifndef STAIR_CLIMBER_SENSORS__HC_SR04_MATH_HPP_
#define STAIR_CLIMBER_SENSORS__HC_SR04_MATH_HPP_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <vector>

namespace stair_climber_sensors
{

// Echo pulse width (ns) -> distance (m). The sound goes to the target and back, hence the / 2.
inline double echo_ns_to_distance(int64_t echo_ns, double speed_of_sound)
{
  return static_cast<double>(echo_ns) * 1e-9 * speed_of_sound / 2.0;
}

// Distance -> value for sensor_msgs/Range, following the message definition:
// -inf = closer than min_range, +inf = nothing within max_range.
inline double to_range_value(double distance, double min_range, double max_range)
{
  if (distance < min_range) {
    return -std::numeric_limits<double>::infinity();
  }
  if (distance > max_range) {
    return std::numeric_limits<double>::infinity();
  }
  return distance;
}

// Median of the last `window` samples (infinities included: they sort to the ends).
class MedianFilter
{
public:
  explicit MedianFilter(std::size_t window)
  : window_(std::max<std::size_t>(window, 1)) {}

  double add(double sample)
  {
    samples_.push_back(sample);
    if (samples_.size() > window_) {
      samples_.pop_front();
    }
    std::vector<double> sorted(samples_.begin(), samples_.end());
    std::sort(sorted.begin(), sorted.end());
    return sorted[sorted.size() / 2];
  }

  void reset() {samples_.clear();}
  std::size_t size() const {return samples_.size();}

private:
  std::size_t window_;
  std::deque<double> samples_;
};

}  // namespace stair_climber_sensors

#endif  // STAIR_CLIMBER_SENSORS__HC_SR04_MATH_HPP_
