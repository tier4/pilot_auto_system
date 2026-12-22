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

#include <gtest/gtest.h>

using autoware::mrm_continue_to_goal_operator::Logic;
using autoware::mrm_continue_to_goal_operator::MrmStatus;

namespace
{
constexpr uint32_t kMode = 3003;
constexpr uint32_t kAutonomous = 1002;
}  // namespace

TEST(Logic, InactiveWithoutModeId)
{
  Logic logic(1.0);
  logic.on_request(kMode);
  EXPECT_FALSE(logic.is_active());
  EXPECT_EQ(logic.status(), MrmStatus::kNormal);
}

TEST(Logic, ActiveWhileRequested)
{
  Logic logic(1.0);
  logic.on_mode_id(kMode);
  logic.on_request(kAutonomous);
  EXPECT_FALSE(logic.is_active());
  logic.on_request(kMode);
  EXPECT_TRUE(logic.is_active());
  EXPECT_EQ(logic.status(), MrmStatus::kOperating);
  logic.on_request(kAutonomous);
  EXPECT_EQ(logic.status(), MrmStatus::kNormal);
}

TEST(Logic, SucceededOnArrival)
{
  Logic logic(1.0);
  logic.on_mode_id(kMode);
  logic.on_request(kMode);
  EXPECT_FALSE(logic.should_request_stop(0.0));
  logic.on_route_arrived(true);
  EXPECT_EQ(logic.status(), MrmStatus::kSucceeded);
  EXPECT_TRUE(logic.should_request_stop(0.0));
}

TEST(Logic, StopRequestIsThrottled)
{
  Logic logic(1.0);
  logic.on_mode_id(kMode);
  logic.on_request(kMode);
  logic.on_route_arrived(true);
  EXPECT_TRUE(logic.should_request_stop(10.0));
  EXPECT_FALSE(logic.should_request_stop(10.5));
  EXPECT_TRUE(logic.should_request_stop(11.0));
}

TEST(Logic, NoStopRequestOnceStopped)
{
  Logic logic(1.0);
  logic.on_mode_id(kMode);
  logic.on_request(kMode);
  logic.on_route_arrived(true);
  logic.on_operation_mode_stop(true);
  EXPECT_FALSE(logic.should_request_stop(0.0));
}

TEST(Logic, NoStopRequestWhenInactive)
{
  Logic logic(1.0);
  logic.on_mode_id(kMode);
  logic.on_route_arrived(true);
  logic.on_request(kAutonomous);
  EXPECT_FALSE(logic.should_request_stop(0.0));
}
