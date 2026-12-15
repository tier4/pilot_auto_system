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

#ifndef SUB_ECU_FAULT_MONITOR_HPP_
#define SUB_ECU_FAULT_MONITOR_HPP_

#include "judge.hpp"

#include <autoware/agnocast_wrapper/diagnostic_updater.hpp>
#include <autoware/agnocast_wrapper/node.hpp>
#include <rclcpp/rclcpp.hpp>

#include <autoware_adapi_v1_msgs/msg/route_state.hpp>
#include <autoware_internal_debug_msgs/msg/float64_stamped.hpp>
#include <autoware_vehicle_msgs/msg/velocity_report.hpp>
#include <tier4_system_msgs/msg/driving_mode_flag.hpp>

#include <cstdint>
#include <mutex>

namespace autoware::sub_ecu_fault_monitor
{

using autoware_adapi_v1_msgs::msg::RouteState;
using autoware_internal_debug_msgs::msg::Float64Stamped;
using autoware_vehicle_msgs::msg::VelocityReport;
using tier4_system_msgs::msg::DrivingModeFlag;

class SubEcuFaultMonitor : public autoware::agnocast_wrapper::Node
{
public:
  explicit SubEcuFaultMonitor(const rclcpp::NodeOptions & options);

private:
  autoware::agnocast_wrapper::diagnostic_updater::Updater diag_;
  rclcpp::Clock steady_clock_{RCL_STEADY_TIME};
  uint32_t sub_ecu_mode_id_;
  bool enable_sub_ecu_monitoring_;

  std::mutex mutex_;
  Judge judge_;
  JudgeResult result_{};

  AUTOWARE_SUBSCRIPTION_PTR(DrivingModeFlag) sub_sub_ecu_available_;
  AUTOWARE_SUBSCRIPTION_PTR(RouteState) sub_route_state_;
  AUTOWARE_SUBSCRIPTION_PTR(Float64Stamped) sub_remaining_distance_;
  AUTOWARE_SUBSCRIPTION_PTR(VelocityReport) sub_velocity_;
  AUTOWARE_TIMER_PTR timer_;

  double now_sec() const;
  void on_sub_ecu_available(const DrivingModeFlag & msg);
  void on_route_state(const RouteState & msg);
  void on_remaining_distance(const Float64Stamped & msg);
  void on_velocity(const VelocityReport & msg);
  void on_timer();
  void diagnose_sub_ecu_healthy(diagnostic_updater::DiagnosticStatusWrapper & stat);
  void diagnose_continue_to_goal(diagnostic_updater::DiagnosticStatusWrapper & stat);
};

}  // namespace autoware::sub_ecu_fault_monitor

#endif  // SUB_ECU_FAULT_MONITOR_HPP_
