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

#ifndef MRM_CONTINUE_TO_GOAL_OPERATOR_HPP_
#define MRM_CONTINUE_TO_GOAL_OPERATOR_HPP_

#include "logic.hpp"

#include <autoware/agnocast_wrapper/node.hpp>
#include <rclcpp/rclcpp.hpp>

#include <autoware_adapi_v1_msgs/msg/operation_mode_state.hpp>
#include <autoware_adapi_v1_msgs/msg/route_state.hpp>
#include <autoware_system_msgs/srv/change_operation_mode.hpp>
#include <tier4_system_msgs/msg/driving_mode_flag.hpp>
#include <tier4_system_msgs/msg/driving_mode_info.hpp>
#include <tier4_system_msgs/msg/driving_mode_mrm_state.hpp>
#include <tier4_system_msgs/msg/driving_mode_request.hpp>

#include <mutex>
#include <string>

namespace autoware::mrm_continue_to_goal_operator
{

using autoware_adapi_v1_msgs::msg::OperationModeState;
using autoware_adapi_v1_msgs::msg::RouteState;
using autoware_system_msgs::srv::ChangeOperationMode;
using tier4_system_msgs::msg::DrivingModeFlag;
using tier4_system_msgs::msg::DrivingModeInfo;
using tier4_system_msgs::msg::DrivingModeMrmState;
using tier4_system_msgs::msg::DrivingModeRequest;

class MrmContinueToGoalOperator : public autoware::agnocast_wrapper::Node
{
public:
  explicit MrmContinueToGoalOperator(const rclcpp::NodeOptions & options);

private:
  std::string mode_name_;
  rclcpp::Clock steady_clock_{RCL_STEADY_TIME};
  std::mutex mutex_;
  Logic logic_;

  AUTOWARE_PUBLISHER_PTR(DrivingModeFlag) pub_active_;
  AUTOWARE_PUBLISHER_PTR(DrivingModeMrmState) pub_mrm_state_;
  AUTOWARE_SUBSCRIPTION_PTR(DrivingModeInfo) sub_info_;
  AUTOWARE_SUBSCRIPTION_PTR(DrivingModeRequest) sub_request_;
  AUTOWARE_SUBSCRIPTION_PTR(RouteState) sub_route_state_;
  AUTOWARE_SUBSCRIPTION_PTR(OperationModeState) sub_operation_mode_;
  AUTOWARE_CLIENT_PTR(ChangeOperationMode) cli_change_operation_mode_;
  AUTOWARE_TIMER_PTR timer_;

  void on_info(const DrivingModeInfo & msg);
  void on_request(const DrivingModeRequest & msg);
  void on_route_state(const RouteState & msg);
  void on_operation_mode(const OperationModeState & msg);
  void on_timer();

  // Callers must hold mutex_.
  void publish_active();
  void publish_mrm_state();
  void request_stop();
};

}  // namespace autoware::mrm_continue_to_goal_operator

#endif  // MRM_CONTINUE_TO_GOAL_OPERATOR_HPP_
