add_library(dp8382x_example_cli STATIC ../../examples/common/Dp8382xCli.cpp)
target_include_directories(dp8382x_example_cli PUBLIC ../../examples/common)
target_link_libraries(dp8382x_example_cli PUBLIC DP8382x)

add_executable(dp8382x_cli_fixture dp8382x_cli_fixture.cpp)
target_link_libraries(dp8382x_cli_fixture PRIVATE dp8382x_example_cli)
add_executable(dp8382x_console_tests console.cpp)
target_link_libraries(dp8382x_console_tests PRIVATE dp8382x_example_cli)
add_executable(dp8382x_cli_tests processor.cpp)
target_link_libraries(dp8382x_cli_tests PRIVATE dp8382x_example_cli)
find_package(Threads REQUIRED)
add_executable(dp8382x_native_console_tests native_console.cpp)
target_link_libraries(dp8382x_native_console_tests PRIVATE dp8382x_example_cli Threads::Threads)
foreach(target IN ITEMS dp8382x_example_cli dp8382x_cli_fixture dp8382x_console_tests dp8382x_cli_tests dp8382x_native_console_tests)
  set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /UNDEBUG)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -UNDEBUG)
  endif()
endforeach()

foreach(suite IN ITEMS framing input_gap retention concurrent_logs)
  add_test(NAME cli_native_console_${suite} COMMAND dp8382x_native_console_tests ${suite})
  set_tests_properties(cli_native_console_${suite} PROPERTIES TIMEOUT 15)
endforeach()
foreach(suite IN ITEMS grammar loss cached retention routes operation_edges run_edges port_mirror)
  add_test(NAME cli_processor_${suite} COMMAND dp8382x_cli_tests ${suite})
  set_tests_properties(cli_processor_${suite} PROPERTIES TIMEOUT 15)
endforeach()

add_test(NAME cli_native_console_verdict COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/../verify_check_exit.py" "$<TARGET_FILE:dp8382x_native_console_tests>" --empty-suite --incomplete-log)
set_tests_properties(cli_native_console_verdict PROPERTIES TIMEOUT 75)
set(compiled_python_tests
  cli_hil_runner cli_hil_serial cli_hil_campaign cli_hil_features
  cli_hil_features_p22_p25 cli_hil_features_p26_grades cli_hil_soak
  cli_hil_interruptions cli_hil_interruptions_diagnostics cli_hil_interruptions_controls)
if(DP8382X_BUILD_PINNED_IDF_TESTS)
  list(APPEND compiled_python_tests cli_matrix_registrations)
  add_test(NAME cli_matrix_registrations COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../test_cli_coverage.py" --ctest "${CMAKE_CTEST_COMMAND}" "${CMAKE_BINARY_DIR}" -v)
  set_tests_properties(cli_matrix_registrations PROPERTIES TIMEOUT 90)
endif()
add_test(NAME cli_hil_runner COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/../test_hil_runner.py" --fixture "$<TARGET_FILE:dp8382x_cli_fixture>" -v)
set_tests_properties(cli_hil_runner PROPERTIES TIMEOUT 90)
add_test(NAME cli_hil_serial COMMAND "${Python3_EXECUTABLE}" -S
  "${CMAKE_CURRENT_SOURCE_DIR}/../test_hil_serial.py" --fixture "$<TARGET_FILE:dp8382x_cli_fixture>")
# Eight stall probes have individual six-second child watchdogs.
set_tests_properties(cli_hil_serial PROPERTIES TIMEOUT 90)
add_test(NAME cli_hil_campaign COMMAND "${Python3_EXECUTABLE}" -S
  "${CMAKE_CURRENT_SOURCE_DIR}/../test_hil_campaign.py" --fixture "$<TARGET_FILE:dp8382x_cli_fixture>"
  --work-dir "${CMAKE_CURRENT_BINARY_DIR}" -v)
# Includes all compiled campaign cases and over 30,000 field mutations.
set_tests_properties(cli_hil_campaign PROPERTIES TIMEOUT 300)
set(feature_test_command "${Python3_EXECUTABLE}" -S
  "${CMAKE_CURRENT_SOURCE_DIR}/../test_hil_features.py" --fixture "$<TARGET_FILE:dp8382x_cli_fixture>"
  --work-dir "${CMAKE_CURRENT_BINARY_DIR}" -v)
add_test(NAME cli_hil_features COMMAND ${feature_test_command} FeaturePlanTests CompiledFeatureTests)
add_test(NAME cli_hil_features_p22_p25 COMMAND ${feature_test_command} Dp83822And25Tests)
add_test(NAME cli_hil_features_p26_grades COMMAND ${feature_test_command} Dp83826GradeTests)
set_tests_properties(cli_hil_features cli_hil_features_p22_p25 cli_hil_features_p26_grades
  PROPERTIES TIMEOUT 300)
add_test(NAME cli_hil_soak COMMAND "${Python3_EXECUTABLE}" -S
  "${CMAKE_CURRENT_SOURCE_DIR}/../test_hil_soak.py" --fixture "$<TARGET_FILE:dp8382x_cli_fixture>"
  --work-dir "${CMAKE_CURRENT_BINARY_DIR}" -v)
set_tests_properties(cli_hil_soak PROPERTIES TIMEOUT 240)
set(interruption_test_command "${Python3_EXECUTABLE}" -S
  "${CMAKE_CURRENT_SOURCE_DIR}/../test_hil_interruptions.py" --fixture "$<TARGET_FILE:dp8382x_cli_fixture>"
  --work-dir "${CMAKE_CURRENT_BINARY_DIR}" -v)
add_test(NAME cli_hil_interruptions COMMAND ${interruption_test_command}
  Interruptions InterruptionMatrix.test_campaign_boundaries)
foreach(family IN ITEMS diagnostics controls)
  add_test(NAME cli_hil_interruptions_${family} COMMAND ${interruption_test_command}
    InterruptionMatrix.test_${family}_boundaries)
endforeach()
set_tests_properties(cli_hil_interruptions cli_hil_interruptions_diagnostics cli_hil_interruptions_controls
  PROPERTIES TIMEOUT 360)
# Unittest exits successfully when required fixture methods skip.
set_tests_properties(${compiled_python_tests} PROPERTIES
  LABELS compiled_python FAIL_REGULAR_EXPRESSION "OK [(]skipped=;Ran 0 tests")
if(CMAKE_HOST_WIN32)
  # Concurrent fixture launches on Windows can exhaust the suites' wall-clock limits.
  set_tests_properties(cli_hil_runner cli_hil_serial cli_hil_campaign cli_hil_features
    cli_hil_features_p22_p25 cli_hil_features_p26_grades cli_hil_interruptions
    cli_hil_interruptions_diagnostics cli_hil_interruptions_controls
    PROPERTIES RUN_SERIAL TRUE)
endif()
add_test(NAME cli_fiber_transcript COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/fiber_transcript.py" "$<TARGET_FILE:dp8382x_cli_fixture>")
set_tests_properties(cli_fiber_transcript PROPERTIES TIMEOUT 30)
add_test(NAME cli_fixture_transcript COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/fixture_transcript.py" "$<TARGET_FILE:dp8382x_cli_fixture>")
add_test(NAME cli_diagnostic_transcript COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/diagnostic_transcript.py" "$<TARGET_FILE:dp8382x_cli_fixture>")
add_test(NAME cli_control_transcript COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/control_transcript.py" "$<TARGET_FILE:dp8382x_cli_fixture>")
add_test(NAME cli_pin_transcript COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/pin_transcript.py" "$<TARGET_FILE:dp8382x_cli_fixture>")
add_test(NAME cli_selftest_transcript COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/selftest_transcript.py" "$<TARGET_FILE:dp8382x_cli_fixture>")
# The diagnostic matrix starts a separate bounded fixture for each scenario.
set_tests_properties(cli_diagnostic_transcript PROPERTIES TIMEOUT 120)
set_tests_properties(cli_fixture_transcript cli_control_transcript
  cli_pin_transcript cli_selftest_transcript PROPERTIES TIMEOUT 30)

foreach(suite IN ITEMS line_boundaries atomic_records writer_backpressure)
  add_test(NAME cli_console_${suite} COMMAND dp8382x_console_tests ${suite})
  set_tests_properties(cli_console_${suite} PROPERTIES TIMEOUT 15)
endforeach()
