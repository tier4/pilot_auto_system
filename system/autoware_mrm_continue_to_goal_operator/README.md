# autoware_mrm_continue_to_goal_operator

## Overview

This node operates the `main_ecu_continue_to_goal` MRM on the Main ECU.
The MRM is selected by driving_mode_manager when the Sub ECU is faulty and the goal is near (see `autoware_sub_ecu_fault_monitor`).
While the MRM is active, the vehicle keeps driving with the autonomous trajectory and command, because the mode uses the same gates as `autonomous`.
This node does not command the vehicle. It reports the state of the MRM and, at the goal, asks for the stop operation mode.

- While driving_mode_manager requests the mode, the node publishes the active flag of the mode at once, since driving_mode_manager waits for it before switching.
- The MRM state is `OPERATING` until the route arrives at the goal, and `SUCCEEDED` after that.
- After arrival, the node calls the change operation mode service with `STOP` every `stop_request_interval` until the operation mode is `STOP`. The service may refuse it while a mode transition is in progress, so it is retried.

`autonomous` is unavailable while the Sub ECU is faulty, so the vehicle cannot re-engage `autonomous` after stopping at the goal until the Sub ECU recovers.

## Interface

### Input

| Name                              | Type                                             | Description                             |
| --------------------------------- | ------------------------------------------------ | --------------------------------------- |
| `~/input/driving_mode_info`       | `tier4_system_msgs/msg/DrivingModeInfo`          | Mode names and IDs                      |
| `~/input/driving_mode_request`    | `tier4_system_msgs/msg/DrivingModeRequest`       | Mode requested by driving_mode_manager  |
| `~/input/route_state`             | `autoware_adapi_v1_msgs/msg/RouteState`          | Route state (reliable, transient local) |
| `~/input/operation_mode_state`    | `autoware_adapi_v1_msgs/msg/OperationModeState`  | Operation mode                          |

### Output

| Name                           | Type                                          | Description                          |
| ------------------------------ | --------------------------------------------- | ------------------------------------ |
| `~/output/driving_mode_active` | `tier4_system_msgs/msg/DrivingModeFlag`       | Active flag of the mode              |
| `~/output/mrm_state`           | `tier4_system_msgs/msg/DrivingModeMrmState`   | MRM state of the mode                |
| `~/change_operation_mode`      | `autoware_system_msgs/srv/ChangeOperationMode`| Client to request the stop mode      |

## Parameters

| Name                    | Type   | Default                     | Description                                         |
| ----------------------- | ------ | --------------------------- | --------------------------------------------------- |
| `mode_name`             | string | `main_ecu_continue_to_goal` | Name of the mode in driving_mode_manager            |
| `stop_request_interval` | double | 1.0                         | \[s\] Interval of the stop request after arrival     |
| `rate`                  | double | 10.0                        | \[Hz\] Rate of the state publication                 |
