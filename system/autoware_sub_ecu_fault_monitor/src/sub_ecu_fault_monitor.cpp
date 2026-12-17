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

#include "sub_ecu_fault_monitor.hpp"

#include <diagnostic_msgs/msg/diagnostic_status.hpp>

#include <functional>
#include <mutex>

namespace autoware::sub_ecu_fault_monitor
{

namespace
{
JudgeParam load_param(autoware::agnocast_wrapper::Node & node)
{
  JudgeParam param;
  param.goal_distance_threshold = node.declare_parameter<double>("goal_distance_threshold");
  param.sub_ecu_timeout = node.declare_parameter<double>("sub_ecu_timeout");
  param.distance_timeout = node.declare_parameter<double>("distance_timeout");
  param.max_travel_distance = node.declare_parameter<double>("max_travel_distance");
  param.velocity_timeout = node.declare_parameter<double>("velocity_timeout");
  return param;
}

RouteStatus to_route_status(uint16_t state)
{
  // clang-format off
  switch (state) {
    case RouteState::UNSET:    return RouteStatus::kUnset;
    case RouteState::SET:      return RouteStatus::kSet;
    case RouteState::ARRIVED:  return RouteStatus::kArrived;
    case RouteState::CHANGING: return RouteStatus::kChanging;
    default:                   return RouteStatus::kUnknown;
  }
  // clang-format on
}
}  // namespace

SubEcuFaultMonitor::SubEcuFaultMonitor(const rclcpp::NodeOptions & options)
: Node("sub_ecu_fault_monitor", options), diag_(this, 0.1), judge_(load_param(*this))
{
  using std::placeholders::_1;

  sub_ecu_mode_id_ = static_cast<uint32_t>(declare_parameter<int64_t>("sub_ecu_mode_id"));
  enable_sub_ecu_monitoring_ = declare_parameter<bool>("enable_sub_ecu_monitoring");
  const auto rate = declare_parameter<double>("rate");

  on_timer();

  diag_.setHardwareID("none");
  diag_.add("sub_ecu_healthy", this, &SubEcuFaultMonitor::diagnose_sub_ecu_healthy);
  diag_.add("continue_to_goal_available", this, &SubEcuFaultMonitor::diagnose_continue_to_goal);

  // The Sub ECU publishes this topic from several nodes, each with its own mode items, so a
  // message may not contain the monitored mode. Keep a deep queue so that none of them is dropped.
  sub_sub_ecu_available_ = create_subscription<DrivingModeFlag>(
    "~/input/sub_ecu_driving_mode_available", rclcpp::QoS(10),
    std::bind(&SubEcuFaultMonitor::on_sub_ecu_available, this, _1));
  sub_route_state_ = create_subscription<RouteState>(
    "~/input/route_state", rclcpp::QoS(1).reliable().transient_local(),
    std::bind(&SubEcuFaultMonitor::on_route_state, this, _1));
  sub_remaining_distance_ = create_subscription<Float64Stamped>(
    "~/input/remaining_distance", rclcpp::QoS(1),
    std::bind(&SubEcuFaultMonitor::on_remaining_distance, this, _1));
  sub_velocity_ = create_subscription<VelocityReport>(
    "~/input/velocity", rclcpp::QoS(10), std::bind(&SubEcuFaultMonitor::on_velocity, this, _1));

  timer_ = autoware::agnocast_wrapper::create_timer(
    this, get_clock(), rclcpp::Rate(rate).period(), std::bind(&SubEcuFaultMonitor::on_timer, this));
}

double SubEcuFaultMonitor::now_sec() const
{
  return steady_clock_.now().seconds();
}

void SubEcuFaultMonitor::on_sub_ecu_available(const DrivingModeFlag & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  for (const auto & item : msg.items) {
    if (item.mode == sub_ecu_mode_id_) {
      judge_.on_sub_ecu_flag(now_sec(), item.flag);
    }
  }
}

void SubEcuFaultMonitor::on_route_state(const RouteState & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  judge_.on_route_status(to_route_status(msg.state));
}

void SubEcuFaultMonitor::on_remaining_distance(const Float64Stamped & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  judge_.on_remaining_distance(now_sec(), msg.data);
}

void SubEcuFaultMonitor::on_velocity(const VelocityReport & msg)
{
  std::lock_guard<std::mutex> lock(mutex_);
  judge_.on_velocity(now_sec(), msg.longitudinal_velocity);
}

void SubEcuFaultMonitor::on_timer()
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (!enable_sub_ecu_monitoring_) {
    // Without a Sub ECU (non-redundant configuration), never block autonomous driving. The
    // continue-to-goal MRM is never selected either, since the Sub ECU is never faulty.
    result_.sub_ecu_healthy = true;
    result_.continue_to_goal = false;
    result_.continue_to_goal_available = true;
    result_.sub_ecu_message = "Sub ECU monitoring is disabled";
    result_.continue_to_goal_message = "Sub ECU monitoring is disabled";
    return;
  }

  const auto prev = result_;
  result_ = judge_.update(now_sec());

  if (prev.sub_ecu_healthy != result_.sub_ecu_healthy) {
    if (result_.sub_ecu_healthy) {
      RCLCPP_INFO(get_logger(), "Sub ECU recovered");
    } else {
      RCLCPP_WARN(
        get_logger(), "Sub ECU fault: %s / %s", result_.sub_ecu_message.c_str(),
        result_.continue_to_goal_message.c_str());
    }
  }
}

void SubEcuFaultMonitor::diagnose_sub_ecu_healthy(
  diagnostic_updater::DiagnosticStatusWrapper & stat)
{
  using diagnostic_msgs::msg::DiagnosticStatus;
  std::lock_guard<std::mutex> lock(mutex_);
  const auto level = result_.sub_ecu_healthy ? DiagnosticStatus::OK : DiagnosticStatus::ERROR;
  stat.summary(level, result_.sub_ecu_message);
}

void SubEcuFaultMonitor::diagnose_continue_to_goal(
  diagnostic_updater::DiagnosticStatusWrapper & stat)
{
  using diagnostic_msgs::msg::DiagnosticStatus;
  std::lock_guard<std::mutex> lock(mutex_);
  const auto level =
    result_.continue_to_goal_available ? DiagnosticStatus::OK : DiagnosticStatus::ERROR;
  stat.summary(level, result_.continue_to_goal_message);
}

}  // namespace autoware::sub_ecu_fault_monitor

#include <rclcpp_components/register_node_macro.hpp>
RCLCPP_COMPONENTS_REGISTER_NODE(autoware::sub_ecu_fault_monitor::SubEcuFaultMonitor)
