add_library(pico_battery INTERFACE)

target_sources(pico_battery INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/battery_monitor.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/${PICO_OS_PLATFORM}/battery_adc.cpp
)

target_link_libraries(pico_battery INTERFACE pico_logger pico_mjson pico_simple_util pico_commands)
target_include_directories(pico_battery INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

if (NOT PICO_OS_PLATFORM STREQUAL "linux")
  target_link_libraries(pico_battery INTERFACE hardware_adc)
endif()

set(PICO_BATTERY_COMMANDS ${CMAKE_CURRENT_SOURCE_DIR}/commands CACHE INTERNAL "pico_battery's commands")
