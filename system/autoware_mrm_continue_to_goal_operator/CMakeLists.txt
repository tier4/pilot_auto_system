cmake_minimum_required(VERSION 3.14)
project(autoware_mrm_continue_to_goal_operator)

find_package(autoware_cmake REQUIRED)
autoware_package()

ament_auto_add_library(${PROJECT_NAME}_component SHARED
  src/logic.cpp
  src/mrm_continue_to_goal_operator.cpp
)

autoware_agnocast_wrapper_register_node(${PROJECT_NAME}_component
  PLUGIN "autoware::mrm_continue_to_goal_operator::MrmContinueToGoalOperator"
  EXECUTABLE ${PROJECT_NAME}_node
  ROS2_EXECUTOR SingleThreadedExecutor
  AGNOCAST_EXECUTOR AgnocastOnlyCallbackIsolatedExecutor
)

if(BUILD_TESTING)
  ament_auto_add_gtest(test_${PROJECT_NAME}
    test/test_logic.cpp
    src/logic.cpp
  )
  target_include_directories(test_${PROJECT_NAME} PRIVATE src)
endif()

ament_auto_package(INSTALL_TO_SHARE
  launch
  config
)
