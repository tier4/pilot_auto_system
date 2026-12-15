# autoware_sub_ecu_fault_monitor

## Overview

This node runs on the Main ECU and watches the Sub ECU.
When the Sub ECU becomes faulty, it decides once whether the vehicle may keep driving to the goal, and keeps that decision until the Sub ECU recovers.
The result is published as diagnostics, and the diagnostic graph turns it into the availability of the driving modes.

- `sub_ecu_healthy` is linked to the `autonomous` mode. A Sub ECU fault makes `autonomous` unavailable, so the vehicle cannot engage or stay in `autonomous` until the Sub ECU recovers.
- `continue_to_goal_available` is linked to the `main_ecu_continue_to_goal` MRM. It is ERROR only while the Sub ECU is faulty and the decision at the fault was "stop", so it reports an error only when one exists. It is OK in normal operation, and the decision logic plugin selects `main_ecu_continue_to_goal` only from `autonomous` or `main_ecu_continue_to_goal` itself, so the MRM is entered only on a Sub ECU fault.

| Sub ECU | Decision at the fault | `sub_ecu_healthy` | `continue_to_goal_available` |
| ------- | --------------------- | ----------------- | ---------------------------- |
| healthy | -                     | OK                | OK                           |
| faulty  | continue to goal      | ERROR             | OK                           |
| faulty  | stop                  | ERROR             | ERROR                        |

## Sub ECU fault

The Sub ECU is faulty when either of the following holds.

- The flag of `sub_ecu_mode_id` in the Sub ECU `DrivingModeFlag` is false.
- The flag of `sub_ecu_mode_id` is not received for `sub_ecu_timeout`. This also covers a Sub ECU that is down, since the domain bridge stops with it.

The Sub ECU topic is published by several nodes, each with its own mode items, so a message that does not contain `sub_ecu_mode_id` is ignored.

## Decision at the fault

The decision is taken at the moment the Sub ECU becomes faulty, and is not taken again until the Sub ECU recovers.

| Route state | Remaining distance                     | Decision         |
| ----------- | -------------------------------------- | ---------------- |
| `SET`       | fresh and `<= goal_distance_threshold` | continue to goal |
| `SET`       | fresh and `> goal_distance_threshold`  | stop             |
| `SET`       | older than `distance_timeout`          | stop             |
| other       | any                                    | stop             |

## Limit of the distance traveled after the fault

While continuing to the goal, the node counts the distance traveled after the fault by integrating the vehicle velocity.
The decision turns to "stop" when the distance exceeds `max_travel_distance`, so the vehicle never drives farther than this with a faulty Sub ECU, even when the route changes after the fault.
It also turns to "stop" when the velocity is not received for `velocity_timeout`, since the distance cannot be counted.
Like the decision at the fault, this is kept until the Sub ECU recovers.

## Interface

### Input

| Name                                     | Type                                               | Description                                 |
| ---------------------------------------- | -------------------------------------------------- | ------------------------------------------- |
| `~/input/sub_ecu_driving_mode_available` | `tier4_system_msgs/msg/DrivingModeFlag`            | Driving mode availability of the Sub ECU    |
| `~/input/route_state`                    | `autoware_adapi_v1_msgs/msg/RouteState`            | Route state (reliable, transient local)     |
| `~/input/remaining_distance`             | `autoware_internal_debug_msgs/msg/Float64Stamped`  | Remaining route distance to the goal \[m\]  |
| `~/input/velocity`                       | `autoware_vehicle_msgs/msg/VelocityReport`         | Vehicle velocity, to count the distance traveled |

### Output

| Name           | Type                                    | Description                                                       |
| -------------- | --------------------------------------- | ----------------------------------------------------------------- |
| `/diagnostics` | `diagnostic_msgs/msg/DiagnosticArray`   | `sub_ecu_healthy` and `continue_to_goal_available` |

## Parameters

| Name                      | Type   | Default | Description                                                              |
| ------------------------- | ------ | ------- | ------------------------------------------------------------------------ |
| `enable_sub_ecu_monitoring` | bool | true  | Set false without a Sub ECU. Then `sub_ecu_healthy` and `continue_to_goal_available` are always OK |
| `sub_ecu_mode_id`         | int    | 4002    | Sub ECU mode whose availability tells whether the Sub ECU is healthy     |
| `goal_distance_threshold` | double | 5000.0  | \[m\] Continue to the goal when the remaining distance is at most this   |
| `sub_ecu_timeout`         | double | 1.0     | \[s\] Timeout of the Sub ECU flag                                        |
| `distance_timeout`        | double | 3.0     | \[s\] The remaining distance is ignored when older than this             |
| `max_travel_distance`     | double | 5000.0  | \[m\] Stop continuing when the distance traveled after the fault exceeds this |
| `velocity_timeout`        | double | 1.0     | \[s\] Stop continuing when the velocity is not received for this time  |
| `rate`                    | double | 10.0    | \[Hz\] Rate of the decision                                              |
