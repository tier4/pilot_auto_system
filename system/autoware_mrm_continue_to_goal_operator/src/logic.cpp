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

#include "logic.hpp"

namespace autoware::mrm_continue_to_goal_operator
{

Logic::Logic(double stop_request_interval) : stop_request_interval_(stop_request_interval)
{
}

void Logic::on_mode_id(uint32_t id)
{
  mode_id_ = id;
}

void Logic::on_request(uint32_t mode)
{
  const bool was_active = is_active();
  requested_mode_ = mode;
  if (!was_active && is_active()) {
    last_stop_request_.reset();
  }
}

void Logic::on_route_arrived(bool arrived)
{
  route_arrived_ = arrived;
}

void Logic::on_operation_mode_stop(bool stop)
{
  operation_mode_stop_ = stop;
}

bool Logic::is_active() const
{
  return mode_id_ && requested_mode_ && mode_id_.value() == requested_mode_.value();
}

MrmStatus Logic::status() const
{
  if (!is_active()) return MrmStatus::kNormal;
  if (route_arrived_) return MrmStatus::kSucceeded;
  return MrmStatus::kOperating;
}

bool Logic::should_request_stop(double now)
{
  if (status() != MrmStatus::kSucceeded) return false;
  if (operation_mode_stop_) return false;
  if (last_stop_request_ && now - last_stop_request_.value() < stop_request_interval_) {
    return false;
  }
  last_stop_request_ = now;
  return true;
}

}  // namespace autoware::mrm_continue_to_goal_operator
