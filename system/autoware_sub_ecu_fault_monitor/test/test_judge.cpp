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

#include <gtest/gtest.h>

using autoware::sub_ecu_fault_monitor::Judge;
using autoware::sub_ecu_fault_monitor::JudgeParam;
using autoware::sub_ecu_fault_monitor::RouteStatus;

namespace
{
JudgeParam make_param()
{
  return JudgeParam{5000.0, 1.0, 3.0, 5000.0, 1.0};
}

// Reports the velocity every 0.1 s from begin to end.
void drive(Judge & judge, double begin, double end, double velocity)
{
  for (int i = 0; begin + 0.1 * i <= end + 1e-9; ++i) {
    judge.on_velocity(begin + 0.1 * i, velocity);
  }
}
}  // namespace

TEST(Judge, NoFlagIsFault)
{
  Judge judge(make_param());
  const auto result = judge.update(0.0);
  EXPECT_FALSE(result.sub_ecu_healthy);
  EXPECT_FALSE(result.continue_to_goal);
  EXPECT_FALSE(result.continue_to_goal_available);
}

TEST(Judge, HealthyWhileFlagIsTrueAndFresh)
{
  Judge judge(make_param());
  judge.on_sub_ecu_flag(10.0, true);
  const auto result = judge.update(10.5);
  EXPECT_TRUE(result.sub_ecu_healthy);
  EXPECT_FALSE(result.continue_to_goal);
  // OK in normal operation: no error is reported while the Sub ECU is healthy.
  EXPECT_TRUE(result.continue_to_goal_available);
}

TEST(Judge, FlagFalseIsFault)
{
  Judge judge(make_param());
  judge.on_sub_ecu_flag(10.0, false);
  EXPECT_FALSE(judge.update(10.1).sub_ecu_healthy);
}

TEST(Judge, FlagTimeoutIsFault)
{
  Judge judge(make_param());
  judge.on_sub_ecu_flag(10.0, true);
  EXPECT_TRUE(judge.update(10.9).sub_ecu_healthy);
  EXPECT_FALSE(judge.update(11.1).sub_ecu_healthy);
}

TEST(Judge, ContinueWhenGoalIsNear)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_sub_ecu_flag(10.0, true);
  judge.on_remaining_distance(10.0, 4999.0);
  judge.on_velocity(10.5, 0.0);
  judge.on_sub_ecu_flag(10.5, false);
  const auto result = judge.update(10.5);
  EXPECT_FALSE(result.sub_ecu_healthy);
  EXPECT_TRUE(result.continue_to_goal);
  EXPECT_TRUE(result.continue_to_goal_available);
}

TEST(Judge, ContinueAtThreshold)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 5000.0);
  judge.on_velocity(10.0, 0.0);
  judge.on_sub_ecu_flag(10.0, false);
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
}

TEST(Judge, StopWhenGoalIsFar)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 5000.1);
  judge.on_sub_ecu_flag(10.0, false);
  const auto result = judge.update(10.0);
  EXPECT_FALSE(result.continue_to_goal);
  EXPECT_FALSE(result.continue_to_goal_available);
}

TEST(Judge, StopWithoutRoute)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kUnset);
  judge.on_remaining_distance(10.0, 100.0);
  judge.on_sub_ecu_flag(10.0, false);
  const auto result = judge.update(10.0);
  EXPECT_FALSE(result.continue_to_goal);
  EXPECT_FALSE(result.continue_to_goal_available);
}

TEST(Judge, StopWithStaleDistance)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 100.0);
  judge.on_sub_ecu_flag(14.0, false);
  EXPECT_FALSE(judge.update(14.0).continue_to_goal);
}

TEST(Judge, DecisionIsLatchedWhileFaulty)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 100.0);
  judge.on_velocity(10.0, 0.0);
  judge.on_sub_ecu_flag(10.0, false);
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);

  // Later changes do not affect the decision taken at the fault.
  judge.on_remaining_distance(11.0, 9000.0);
  judge.on_route_status(RouteStatus::kArrived);
  drive(judge, 10.1, 20.0, 0.0);
  EXPECT_TRUE(judge.update(20.0).continue_to_goal);
}

TEST(Judge, DecisionResetsOnRecovery)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 9000.0);
  judge.on_sub_ecu_flag(10.0, false);
  const auto faulty = judge.update(10.0);
  EXPECT_FALSE(faulty.continue_to_goal);
  EXPECT_FALSE(faulty.continue_to_goal_available);

  judge.on_sub_ecu_flag(11.0, true);
  const auto recovered = judge.update(11.0);
  EXPECT_TRUE(recovered.sub_ecu_healthy);
  // The stop decision is released on recovery.
  EXPECT_TRUE(recovered.continue_to_goal_available);

  // A new fault takes a new decision.
  judge.on_remaining_distance(12.0, 100.0);
  judge.on_velocity(12.0, 0.0);
  judge.on_sub_ecu_flag(12.0, false);
  EXPECT_TRUE(judge.update(12.0).continue_to_goal);
}

TEST(Judge, ContinueStaysAvailableAfterRecovery)
{
  // A Sub ECU that recovers on the way to the goal keeps the continue-to-goal MRM available, so
  // the vehicle keeps driving when it cannot return to autonomous driving.
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 100.0);
  judge.on_velocity(10.0, 0.0);
  judge.on_sub_ecu_flag(10.0, false);
  EXPECT_TRUE(judge.update(10.0).continue_to_goal_available);

  judge.on_sub_ecu_flag(11.0, true);
  const auto result = judge.update(11.0);
  EXPECT_TRUE(result.sub_ecu_healthy);
  EXPECT_TRUE(result.continue_to_goal_available);
}

namespace
{
// Sub ECU fault at 10.0 with the goal 100 m ahead, and a travel limit of 100 m.
Judge make_continuing_judge()
{
  auto param = make_param();
  param.max_travel_distance = 100.0;
  Judge judge(param);
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 100.0);
  judge.on_velocity(10.0, 10.0);
  judge.on_sub_ecu_flag(10.0, false);
  return judge;
}
}  // namespace

TEST(Judge, ContinueWithinTravelLimit)
{
  auto judge = make_continuing_judge();
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
  drive(judge, 10.1, 19.0, 10.0);  // 90 m
  EXPECT_TRUE(judge.update(19.0).continue_to_goal);
}

TEST(Judge, StopWhenTravelExceedsLimit)
{
  auto judge = make_continuing_judge();
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
  drive(judge, 10.1, 20.5, 10.0);  // 105 m
  const auto result = judge.update(20.5);
  EXPECT_FALSE(result.sub_ecu_healthy);
  EXPECT_FALSE(result.continue_to_goal);
  EXPECT_FALSE(result.continue_to_goal_available);
}

TEST(Judge, TravelLimitHoldsAfterRouteChange)
{
  // A new route after the fault does not extend the distance the vehicle may travel.
  auto judge = make_continuing_judge();
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
  judge.on_route_status(RouteStatus::kChanging);
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(11.0, 3000.0);
  drive(judge, 10.1, 20.5, 10.0);  // 105 m
  EXPECT_FALSE(judge.update(20.5).continue_to_goal);
}

TEST(Judge, StopIsLatchedAfterTravelLimit)
{
  auto judge = make_continuing_judge();
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
  drive(judge, 10.1, 20.5, 10.0);
  EXPECT_FALSE(judge.update(20.5).continue_to_goal);
  drive(judge, 20.6, 30.0, 0.0);
  EXPECT_FALSE(judge.update(30.0).continue_to_goal);
}

TEST(Judge, ReverseCountsAsTravel)
{
  auto judge = make_continuing_judge();
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
  drive(judge, 10.1, 20.5, -10.0);
  EXPECT_FALSE(judge.update(20.5).continue_to_goal);
}

TEST(Judge, StopWhenVelocityIsLost)
{
  auto judge = make_continuing_judge();
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
  drive(judge, 10.1, 12.0, 10.0);
  EXPECT_TRUE(judge.update(12.5).continue_to_goal);
  EXPECT_FALSE(judge.update(13.1).continue_to_goal);
}

TEST(Judge, StopWithoutVelocityAtFault)
{
  Judge judge(make_param());
  judge.on_route_status(RouteStatus::kSet);
  judge.on_remaining_distance(10.0, 100.0);
  judge.on_sub_ecu_flag(10.0, false);
  EXPECT_FALSE(judge.update(10.0).continue_to_goal);
}

TEST(Judge, TravelResetsOnRecovery)
{
  auto judge = make_continuing_judge();
  EXPECT_TRUE(judge.update(10.0).continue_to_goal);
  drive(judge, 10.1, 19.0, 10.0);  // 90 m
  judge.on_sub_ecu_flag(19.0, true);
  EXPECT_TRUE(judge.update(19.0).sub_ecu_healthy);

  // A new fault starts counting from zero.
  judge.on_remaining_distance(19.0, 100.0);
  judge.on_sub_ecu_flag(19.5, false);
  drive(judge, 19.1, 19.5, 10.0);
  EXPECT_TRUE(judge.update(19.5).continue_to_goal);
  drive(judge, 19.6, 27.5, 10.0);  // 80 m after the new fault
  EXPECT_TRUE(judge.update(27.5).continue_to_goal);
}
