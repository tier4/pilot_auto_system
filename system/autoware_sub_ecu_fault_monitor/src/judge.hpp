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

#ifndef JUDGE_HPP_
#define JUDGE_HPP_

#include <optional>
#include <string>

namespace autoware::sub_ecu_fault_monitor
{

struct JudgeParam
{
  double goal_distance_threshold;  // [m]
  double sub_ecu_timeout;          // [s]
  double distance_timeout;         // [s]
  double max_travel_distance;      // [m] Limit of the distance traveled after the Sub ECU fault.
  double velocity_timeout;         // [s]
};

enum class RouteStatus { kUnknown, kUnset, kSet, kArrived, kChanging };

struct JudgeResult
{
  // True while the Sub ECU reports its monitored mode as available and the report is fresh.
  bool sub_ecu_healthy;
  // True while the Sub ECU is faulty and the decision taken at the fault was "continue to goal".
  bool continue_to_goal;
  // False only while the Sub ECU is faulty and the decision taken at the fault was "stop".
  // This is OK in normal operation, so that the diagnostics report an error only when one exists.
  bool continue_to_goal_available;
  std::string sub_ecu_message;
  std::string continue_to_goal_message;
};

/// Decides whether the Sub ECU is healthy and, at the moment it becomes faulty, whether the
/// vehicle may continue to the goal. The decision is latched until the Sub ECU recovers.
/// While continuing, the distance traveled after the fault is counted from the vehicle velocity,
/// and the decision turns to "stop" when it exceeds max_travel_distance or the velocity is lost.
/// Times are given in seconds of a single monotonic clock chosen by the caller.
class Judge
{
public:
  explicit Judge(const JudgeParam & param);

  void on_sub_ecu_flag(double now, bool flag);
  void on_route_status(RouteStatus status);
  void on_remaining_distance(double now, double distance);
  void on_velocity(double now, double velocity);

  JudgeResult update(double now);

private:
  JudgeParam param_;
  std::optional<double> sub_ecu_stamp_;
  bool sub_ecu_flag_ = false;
  RouteStatus route_status_ = RouteStatus::kUnknown;
  std::optional<double> distance_stamp_;
  double distance_ = 0.0;
  std::optional<double> velocity_stamp_;
  double velocity_ = 0.0;
  // Distance traveled while continuing to the goal after the Sub ECU fault.
  double traveled_ = 0.0;

  // Decision latched at the moment the Sub ECU became faulty. Empty while the Sub ECU is healthy.
  std::optional<bool> decision_;
  std::string decision_message_;

  bool is_sub_ecu_healthy(double now, std::string & message) const;
  void decide(double now);
  bool is_continuing() const;
  void check_travel(double now);
};

}  // namespace autoware::sub_ecu_fault_monitor

#endif  // JUDGE_HPP_
