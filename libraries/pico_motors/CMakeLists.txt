add_library(pico_motors INTERFACE)

target_sources(pico_motors INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/pwm_motor.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/motor_manager.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/motor_args.cpp
)

target_link_libraries(pico_motors INTERFACE pico_logger pico_mjson pico_simple_util pico_commands)
target_include_directories(pico_motors INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

set(PICO_MOTORS_COMMANDS ${CMAKE_CURRENT_SOURCE_DIR}/commands CACHE INTERNAL "pico_motors' commands")
