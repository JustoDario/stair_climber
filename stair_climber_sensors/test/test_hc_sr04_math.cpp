#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "stair_climber_sensors/hc_sr04_math.hpp"

using stair_climber_sensors::echo_ns_to_distance;
using stair_climber_sensors::MedianFilter;
using stair_climber_sensors::to_range_value;

constexpr double kInf = std::numeric_limits<double>::infinity();

TEST(EchoToDistance, KnownValues)
{
  // 10 cm there and back at 343 m/s = 583.09 us
  EXPECT_NEAR(echo_ns_to_distance(583090, 343.0), 0.10, 1e-5);
  EXPECT_NEAR(echo_ns_to_distance(2915452, 343.0), 0.50, 1e-5);
  EXPECT_DOUBLE_EQ(echo_ns_to_distance(0, 343.0), 0.0);
}

TEST(ToRangeValue, Limits)
{
  EXPECT_DOUBLE_EQ(to_range_value(0.30, 0.02, 4.0), 0.30);
  EXPECT_DOUBLE_EQ(to_range_value(0.02, 0.02, 4.0), 0.02);
  EXPECT_DOUBLE_EQ(to_range_value(4.0, 0.02, 4.0), 4.0);
  EXPECT_EQ(to_range_value(0.01, 0.02, 4.0), -kInf);
  EXPECT_EQ(to_range_value(4.5, 0.02, 4.0), kInf);
}

TEST(MedianFilter, RejectsOneSpike)
{
  MedianFilter f(5);
  EXPECT_DOUBLE_EQ(f.add(0.30), 0.30);
  f.add(0.31);
  f.add(3.50);  // spurious echo
  f.add(0.29);
  EXPECT_DOUBLE_EQ(f.add(0.30), 0.30);
  EXPECT_EQ(f.size(), 5u);
}

TEST(MedianFilter, SlidingWindowAndInfinities)
{
  MedianFilter f(3);
  f.add(0.5);
  f.add(kInf);
  EXPECT_EQ(f.add(kInf), kInf);   // most samples out of range -> out of range
  EXPECT_EQ(f.add(0.2), kInf);    // window: inf, inf, 0.2
  f.add(0.2);
  EXPECT_DOUBLE_EQ(f.add(0.2), 0.2);
  EXPECT_EQ(f.size(), 3u);
  EXPECT_EQ(f.add(-kInf), 0.2);
}

TEST(MedianFilter, WindowZeroBehavesAsOne)
{
  MedianFilter f(0);
  EXPECT_DOUBLE_EQ(f.add(1.0), 1.0);
  EXPECT_DOUBLE_EQ(f.add(2.0), 2.0);
}
