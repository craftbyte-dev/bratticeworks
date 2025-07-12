include(FetchContent)

FetchContent_Declare(Catch2
  URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.0.tar.gz
  URL_HASH SHA256=1ab2de20460d4641553addfdfe6acd4109d871d5531f8f519a52ea4926303087
  SYSTEM)
FetchContent_MakeAvailable(Catch2)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)

add_executable(bratticeworks_tests
  air_test.cpp
  duct_test.cpp
  economics_test.cpp
  examples_test.cpp
  fan_test.cpp
  airway_test.cpp
  calibrate_test.cpp
  check_test.cpp
  cli_network_test.cpp
  cli_survey_test.cpp
  cli_test.cpp
  cli_tools_test.cpp
  column_test.cpp
  gas_test.cpp
  json_test.cpp
  ladder_test.cpp
  meshes_test.cpp
  natural_test.cpp
  network_reader_test.cpp
  network_test.cpp
  network_writer_test.cpp
  numeric_test.cpp
  properties_test.cpp
  readme_test.cpp
  regulator_test.cpp
  results_test.cpp
  scenario_test.cpp
  schematic_test.cpp
  sensitivity_test.cpp
  shock_test.cpp
  solver_test.cpp
  summary_test.cpp
  survey_test.cpp
  table_test.cpp
  text_test.cpp
  traverse_test.cpp
  units_test.cpp)
target_link_libraries(bratticeworks_tests PRIVATE bratticeworks::cli Catch2::Catch2WithMain)
target_include_directories(bratticeworks_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/cli)
target_compile_definitions(bratticeworks_tests PRIVATE
  BRATTICEWORKS_EXAMPLES="${PROJECT_SOURCE_DIR}/examples")
bratticeworks_warnings(bratticeworks_tests)
bratticeworks_coverage(bratticeworks_tests)
bratticeworks_sanitize(bratticeworks_tests)

catch_discover_tests(bratticeworks_tests)
