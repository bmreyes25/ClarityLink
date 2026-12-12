cmake_minimum_required(VERSION 3.20)
project(claritylink_native_info_test C)

enable_testing()

add_executable(test_honda_setup_bridge
  honda_setup_bridge_harness.c
  ../../../src/claritylink-jmcs/native/honda_setup_bridge.c
  ../../../src/claritylink-jmcs/native/setup_dispatch.c)
target_compile_options(test_honda_setup_bridge PRIVATE
  -Wall -Wextra -Werror -UNDEBUG -std=c11)
add_test(NAME honda_setup_bridge COMMAND test_honda_setup_bridge)

add_executable(test_honda_setup_transport
  honda_setup_transport_harness.c
  ../../../src/claritylink-jmcs/native/setup_dispatch.c
  ../../../src/claritylink-jmcs/native/honda_setup_bridge.c
  ../../../src/claritylink-jmcs/native/honda_setup_transport.c)
target_compile_options(test_honda_setup_transport PRIVATE
  -Wall -Wextra -Werror -UNDEBUG -std=c11)
add_test(NAME honda_setup_transport COMMAND test_honda_setup_transport)

add_executable(test_honda_cflite_adapter_synthetic
  honda_cflite_adapter_synthetic_harness.c
  ../../../src/claritylink-jmcs/native/honda_cflite_adapter.c)
target_compile_options(test_honda_cflite_adapter_synthetic PRIVATE
  -Wall -Wextra -Werror -UNDEBUG -std=c11)
add_test(NAME honda_cflite_adapter_synthetic
  COMMAND test_honda_cflite_adapter_synthetic)

if(APPLE)
  add_executable(test_info_augmentation
    test_info_augmentation.c
    ../../../src/claritylink-jmcs/native/info_augmentation.c
    ../../../src/claritylink-jmcs/native/receiver_display_state.c)
  target_compile_options(test_info_augmentation PRIVATE
    -Wall -Wextra -Werror -UNDEBUG -std=c11)
  target_link_libraries(test_info_augmentation PRIVATE
    "-framework CoreFoundation")
  add_test(NAME native_info_augmentation COMMAND test_info_augmentation)
  add_executable(test_receiver_display_state
    test_receiver_display_state.c
    ../../../src/claritylink-jmcs/native/receiver_display_state.c)
  target_compile_options(test_receiver_display_state PRIVATE
    -Wall -Wextra -Werror -UNDEBUG -std=c11)
  target_link_libraries(test_receiver_display_state PRIVATE
    "-framework CoreFoundation")
  add_test(NAME native_receiver_display_state COMMAND test_receiver_display_state)
else()
  add_test(NAME native_info_augmentation_requires_host_cf
    COMMAND ${CMAKE_COMMAND} -E echo "SKIP: host CoreFoundation harness requires macOS")
  set_tests_properties(native_info_augmentation_requires_host_cf PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: host CoreFoundation")
  add_test(NAME native_receiver_display_state_requires_host_cf
    COMMAND ${CMAKE_COMMAND} -E echo "SKIP: host CoreFoundation harness requires macOS")
  set_tests_properties(native_receiver_display_state_requires_host_cf PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: host CoreFoundation")
endif()
