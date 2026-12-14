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

#include "mrm_continue_to_goal_operator.hpp"

#include <functional>
#include <memory>
#include <mutex>

namespace autoware::mrm_continue_to_goal_operator
{

MrmContinueToGoalOperator::MrmContinueToGoalOperator(const rclcpp::NodeOptions & options)
: Node("mrm_continue_to_goal_operator", options),
  mode_name_(declare_parameter<std::string>("mode_name")),
  logic_(declare_parameter<double>("stop_request_interval"))
{
  using std::placeholders::_1;
  const auto rate = declare_parameter<double>("rate");

  pub_active_ = create_publisher<DrivingModeFlag>("~/output/driving_mode_active", 1);
  pub_mrm_state_ = create_publisher<DrivingModeMrmState>("~/output/mrm_state", 1);

  sub_info_ = create_subscription<DrivingModeInfo>(
    "~/input/driving_mode_info", rclcpp::QoS(1).transient_local(),
    std::bind(&MrmContinueToGoalOperator::on_info, this, _1));
  sub_request_ = create_subscription<DrivingModeRequest>(
    "~/input/driving_mode_request", 1,
    std::bind(&MrmContinueToGoalOperator::on_request, this, _1));
  sub_route_state_ = create_subscription<RouteState>(
    "~/input/route_state", rclcpp::QoS(1).reliable().transient_local(),
    std::bind(&MrmContinueToGoalOperator::on_route_state, this, _1));
  sub_operation_mode_ = create_subscription<OperationModeState>(
    "~/input/operation_mode_state", rclcpp::QoS(1).transient_local(),
    std::bind(&MrmContinueToGoalOperator::on_operation_mode, this, _1));

  cli_change_operation_mode_ = create_client<ChangeOperationMode>("~/change_operation_mode");

  timer_ = autoware::agnocast_wrapper::create_timer(
    this, get_clock(), rclcpp::Rate(rate).period(),
    std::bind(&MrmContinueToGoalOperator::on_timer, this));
}

void MrmContinueToGoalOperator::on_info(const DrivingModeInfo & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  for (const auto & item : msg.items) {
    if (item.name == mode_name_) {
      logic_.on_mode_id(item.mode);
    }
  }
}

void MrmContinueToGoalOperator::on_request(const DrivingModeRequest & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  const bool was_active = logic_.is_active();
  logic_.on_request(msg.mode);
  if (was_active == logic_.is_active()) return;

  // driving_mode_manager waits for the active flag before switching, so publish it at once.
  publish_active();
  publish_mrm_state();
  if (logic_.is_active()) {
    RCLCPP_INFO(get_logger(), "Execute MRM: %s", mode_name_.c_str());
  } else {
    RCLCPP_INFO(get_logger(), "Cancel MRM: %s", mode_name_.c_str());
  }
}

void MrmContinueToGoalOperator::on_route_state(const RouteState & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  logic_.on_route_arrived(msg.state == RouteState::ARRIVED);
}

void MrmContinueToGoalOperator::on_operation_mode(const OperationModeState & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  logic_.on_operation_mode_stop(msg.mode == OperationModeState::STOP);
}

void MrmContinueToGoalOperator::on_timer()
{
  std::lock_guard<std::mutex> lock(mutex_);
  publish_active();
  publish_mrm_state();
  if (logic_.should_request_stop(steady_clock_.now().seconds())) {
    request_stop();
  }
}

void MrmContinueToGoalOperator::publish_active()
{
  const auto id = logic_.mode_id();
  if (!id) return;

  tier4_system_msgs::msg::DrivingModeFlagItem item;
  item.mode = id.value();
  item.flag = logic_.is_active();

  DrivingModeFlag msg;
  msg.stamp = now();
  msg.items.push_back(item);
  pub_active_->publish(msg);
}

void MrmContinueToGoalOperator::publish_mrm_state()
{
  using tier4_system_msgs::msg::DrivingModeMrmStateItem;
  const auto id = logic_.mode_id();
  if (!id) return;

  DrivingModeMrmStateItem item;
  item.mode = id.value();
  // clang-format off
  switch (logic_.status()) {
    case MrmStatus::kNormal:    item.state = DrivingModeMrmStateItem::NORMAL;    break;
    case MrmStatus::kOperating: item.state = DrivingModeMrmStateItem::OPERATING; break;
    case MrmStatus::kSucceeded: item.state = DrivingModeMrmStateItem::SUCCEEDED; break;
  }
  // clang-format on

  DrivingModeMrmState msg;
  msg.stamp = now();
  msg.items.push_back(item);
  pub_mrm_state_->publish(msg);
}

void MrmContinueToGoalOperator::request_stop()
{
  if (!cli_change_operation_mode_->service_is_ready()) {
    RCLCPP_WARN(get_logger(), "Service unavailable: %s", cli_change_operation_mode_->get_service_name());
    return;
  }
  RCLCPP_INFO(get_logger(), "Arrived at the goal. Request the stop operation mode.");
  const auto request = std::make_shared<ChangeOperationMode::Request>();
  request->mode = ChangeOperationMode::Request::STOP;
  cli_change_operation_mode_->async_send_request(request);
}

}  // namespace autoware::mrm_continue_to_goal_operator

#include <rclcpp_components/register_node_macro.hpp>
RCLCPP_COMPONENTS_REGISTER_NODE(autoware::mrm_continue_to_goal_operator::MrmContinueToGoalOperator)
