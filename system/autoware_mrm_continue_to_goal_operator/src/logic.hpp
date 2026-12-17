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

#ifndef LOGIC_HPP_
#define LOGIC_HPP_

#include <cstdint>
#include <optional>

namespace autoware::mrm_continue_to_goal_operator
{

enum class MrmStatus { kNormal, kOperating, kSucceeded };

/// State of the continue-to-goal MRM, independent of ROS.
/// The MRM is active while driving_mode_manager requests its mode. It succeeds when the route
/// arrives at the goal, and then asks for the stop operation mode until the request leaves it.
class Logic
{
public:
  explicit Logic(double stop_request_interval);

  void on_mode_id(uint32_t id);
  void on_request(uint32_t mode);
  void on_route_arrived(bool arrived);
  void on_operation_mode_stop(bool stop);

  std::optional<uint32_t> mode_id() const { return mode_id_; }
  bool is_active() const;
  MrmStatus status() const;

  /// Returns true when the stop operation mode should be requested now, and records the time.
  bool should_request_stop(double now);

private:
  double stop_request_interval_;
  std::optional<uint32_t> mode_id_;
  std::optional<uint32_t> requested_mode_;
  bool route_arrived_ = false;
  bool operation_mode_stop_ = false;
  std::optional<double> last_stop_request_;
};

}  // namespace autoware::mrm_continue_to_goal_operator

#endif  // LOGIC_HPP_
