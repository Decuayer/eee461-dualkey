# DualKey - host (PC) unit tests for the pure-C app/ layer (proposal 9.1).
# Origin: own.
#
#   cmake -S tests/host -B build/host -G Ninja && cmake --build build/host && ctest --test-dir build/host --output-on-failure
#
# app/ must compile cleanly on the PC with -Wall -Wextra -Wpedantic -Wconversion
# -Werror -std=c11 and run under AddressSanitizer + UBSan.

cmake_minimum_required(VERSION 3.22)
project(dualkey_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(DUALKEY_SANITIZE "Build with -fsanitize=address,undefined" ON)

set(FW ${CMAKE_CURRENT_SOURCE_DIR}/../../firmware)

add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes -Werror -g -O1)
if(DUALKEY_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
  add_link_options(-fsanitize=address,undefined)
endif()
include_directories(${FW}/app ${FW}/ports ${FW}/bsp ${FW}/devices ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/fakes ${CMAKE_CURRENT_SOURCE_DIR}/ref)

# app/ code under test, compiled once
add_library(dualkey_app STATIC
    ${FW}/app/protocol.c
    ${FW}/app/access_fsm.c
    ${FW}/app/auth.c
    ${FW}/app/event_queue.c
    ${FW}/app/iso14443a.c
    ${FW}/app/key_debounce.c
    ${FW}/app/line_rx.c
    ${FW}/app/ui_text.c
    ${FW}/app/supply_mon.c
    ${FW}/app/tx_queue.c
    ${FW}/app/user_store.c
    ${FW}/app/uart_cmd.c
    ${FW}/devices/buzzer.c
    ${FW}/devices/font5x7.c
    ${FW}/devices/oled_fb.c)

add_library(dualkey_fakes STATIC
    fakes/fake_irq.c
    fakes/fake_buzzer.c
    fakes/fake_flash.c
    fakes/fake_pcd.c
    ref/crc32_stm32_ref.c)

enable_testing()
foreach(t test_protocol test_event_queue test_ts_compose test_buzzer test_lockout test_supply_mon test_crc32 test_key_debounce test_oled test_iso14443a test_uart_queues test_auth test_user_store test_uart_cmd test_access_fsm)
  add_executable(${t} ${t}.c)
  target_link_libraries(${t} PRIVATE dualkey_app dualkey_fakes)
  add_test(NAME ${t} COMMAND ${t})
endforeach()

# End-to-end: the application layer of main with faked drivers
add_executable(test_app_run test_app_run.c ${FW}/Core/Src/app_run.c)
target_include_directories(test_app_run PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../firmware/Core/Inc)
target_link_libraries(test_app_run PRIVATE dualkey_app dualkey_fakes)
add_test(NAME test_app_run COMMAND test_app_run)
