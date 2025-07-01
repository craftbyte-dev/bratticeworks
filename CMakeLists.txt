cmake_minimum_required(VERSION 3.25)

project(bratticeworks
  VERSION 0.1.0
  DESCRIPTION "Ventilation network planning for underground mines"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BRATTICEWORKS_BUILD_TESTS "Build the test suite" ${PROJECT_IS_TOP_LEVEL})
option(BRATTICEWORKS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

include(cmake/Warnings.cmake)
include(cmake/Coverage.cmake)
include(cmake/Sanitizers.cmake)
include(GNUInstallDirs)

add_library(bratticeworks_core
  src/air.cpp
  src/airway.cpp
  src/calibrate.cpp
  src/check.cpp
  src/column.cpp
  src/duct.cpp
  src/economics.cpp
  src/fan.cpp
  src/gas.cpp
  src/json.cpp
  src/ladder.cpp
  src/lines.cpp
  src/meshes.cpp
  src/network.cpp
  src/network_reader.cpp
  src/network_writer.cpp
  src/numeric.cpp
  src/regulator.cpp
  src/results.cpp
  src/scenario.cpp
  src/schematic.cpp
  src/sensitivity.cpp
  src/shock.cpp
  src/solver.cpp
  src/summary.cpp
  src/survey.cpp
  src/table.cpp
  src/text.cpp
  src/traverse.cpp
  src/units.cpp)
add_library(bratticeworks::core ALIAS bratticeworks_core)
configure_file(cmake/templates/version.hpp.in
  ${PROJECT_BINARY_DIR}/generated/bratticeworks/version.hpp @ONLY)
target_include_directories(bratticeworks_core PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(bratticeworks_core PUBLIC cxx_std_20)
bratticeworks_warnings(bratticeworks_core)
bratticeworks_coverage(bratticeworks_core)
bratticeworks_sanitize(bratticeworks_core)

add_library(bratticeworks_cli
  src/cli/air_command.cpp
  src/cli/args.cpp
  src/cli/calibrate_command.cpp
  src/cli/check_command.cpp
  src/cli/cli.cpp
  src/cli/common.cpp
  src/cli/duct_command.cpp
  src/cli/fan_command.cpp
  src/cli/file_formats.cpp
  src/cli/gas_commands.cpp
  src/cli/ladder_command.cpp
  src/cli/mix_command.cpp
  src/cli/scenario_command.cpp
  src/cli/schematic_command.cpp
  src/cli/sensitivity_command.cpp
  src/cli/size_command.cpp
  src/cli/solve_command.cpp
  src/cli/summary_command.cpp
  src/cli/survey_command.cpp)
add_library(bratticeworks::cli ALIAS bratticeworks_cli)
target_link_libraries(bratticeworks_cli PUBLIC bratticeworks::core)
bratticeworks_warnings(bratticeworks_cli)
bratticeworks_coverage(bratticeworks_cli)
bratticeworks_sanitize(bratticeworks_cli)

add_executable(bratticeworks src/cli/main.cpp)
target_link_libraries(bratticeworks PRIVATE bratticeworks::cli)
bratticeworks_warnings(bratticeworks)
bratticeworks_coverage(bratticeworks)
bratticeworks_sanitize(bratticeworks)

install(TARGETS bratticeworks RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS bratticeworks_core EXPORT bratticeworksTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/bratticeworks DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES ${PROJECT_BINARY_DIR}/generated/bratticeworks/version.hpp
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/bratticeworks)
install(EXPORT bratticeworksTargets NAMESPACE bratticeworks::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/bratticeworks)
install(FILES cmake/bratticeworksConfig.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/bratticeworks)

if(BRATTICEWORKS_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
