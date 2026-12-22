// Copyright 2026 The Autoware Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "judge.hpp"

#include <cmath>
#include <sstream>
#include <string>

namespace autoware::sub_ecu_fault_monitor
{

Judge::Judge(const JudgeParam & param) : param_(param)
{
}

void Judge::on_sub_ecu_flag(double now, bool flag)
{
  sub_ecu_stamp_ = now;
  sub_ecu_flag_ = flag;
}

void Judge::on_route_status(RouteStatus status)
{
  route_status_ = status;
}

void Judge::on_remaining_distance(double now, double distance)
{
  distance_stamp_ = now;
  distance_ = distance;
}

void Judge::on_velocity(double now, double velocity)
{
  // Integrate the speed over the interval since the previous report. A gap longer than the
  // velocity timeout is not integrated: check_travel stops continuing in that case.
  if (is_continuing() && velocity_stamp_) {
    const double dt = now - velocity_stamp_.value();
    if (0.0 < dt && dt <= param_.velocity_timeout) {
      traveled_ += std::abs(velocity_) * dt;
    }
  }
  velocity_stamp_ = now;
  velocity_ = velocity;
}

bool Judge::is_continuing() const
{
  return decision_.has_value() && decision_.value();
}

bool Judge::is_sub_ecu_healthy(double now, std::string & message) const
{
  if (!sub_ecu_stamp_) {
    message = "no flag received from the Sub ECU";
    return false;
  }
  if (param_.sub_ecu_timeout < now - sub_ecu_stamp_.value()) {
    message = "flag from the Sub ECU timed out";
    return false;
  }
  if (!sub_ecu_flag_) {
    message = "Sub ECU reports its mode as unavailable";
    return false;
  }
  message = "OK";
  return true;
}

void Judge::decide(double now)
{
  traveled_ = 0.0;
  if (route_status_ != RouteStatus::kSet) {
    decision_ = false;
    decision_message_ = "no route at the Sub ECU fault";
    return;
  }
  if (!distance_stamp_ || param_.distance_timeout < now - distance_stamp_.value()) {
    decision_ = false;
    decision_message_ = "no remaining distance at the Sub ECU fault";
    return;
  }

  std::ostringstream ss;
  ss << "remaining distance " << distance_ << " m at the Sub ECU fault (threshold "
     << param_.goal_distance_threshold << " m)";
  decision_ = distance_ <= param_.goal_distance_threshold;
  decision_message_ = ss.str();
}

void Judge::check_travel(double now)
{
  if (!is_continuing()) {
    return;
  }
  if (!velocity_stamp_ || param_.velocity_timeout < now - velocity_stamp_.value()) {
    decision_ = false;
    decision_message_ = "no velocity to count the distance traveled after the Sub ECU fault";
    return;
  }
  if (param_.max_travel_distance < traveled_) {
    std::ostringstream ss;
    ss << "traveled " << traveled_ << " m after the Sub ECU fault (limit "
       << param_.max_travel_distance << " m)";
    decision_ = false;
    decision_message_ = ss.str();
  }
}

JudgeResult Judge::update(double now)
{
  JudgeResult result;
  result.sub_ecu_healthy = is_sub_ecu_healthy(now, result.sub_ecu_message);

  if (result.sub_ecu_healthy) {
    decision_.reset();
    decision_message_.clear();
    result.continue_to_goal = false;
    result.continue_to_goal_available = true;
    result.continue_to_goal_message = "Sub ECU is healthy";
    return result;
  }

  if (!decision_) {
    decide(now);
  }
  check_travel(now);
  result.continue_to_goal = decision_.value();
  result.continue_to_goal_available = result.continue_to_goal;
  if (result.continue_to_goal) {
    std::ostringstream ss;
    ss << "continue to goal: " << decision_message_ << ", traveled " << traveled_ << " m";
    result.continue_to_goal_message = ss.str();
  } else {
    result.continue_to_goal_message = "stop: " + decision_message_;
  }
  return result;
}

}  // namespace autoware::sub_ecu_fault_monitor
