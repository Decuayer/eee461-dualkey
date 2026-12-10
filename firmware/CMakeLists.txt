# DualKey firmware - top-level build (source of truth; CubeIDE >= 1.13 / VS Code can open it).
# Origin: own.
#
#   cmake --preset hw-debug   && cmake --build --preset hw-debug
#   cmake --preset hw-release && cmake --build --preset hw-release
#   cmake --preset sim        && cmake --build --preset sim        # Wokwi (-DSIM_BUILD)

cmake_minimum_required(VERSION 3.22)
project(dualkey VERSION 0.1.0 LANGUAGES C ASM)

option(DUALKEY_SIM "Build for the Wokwi simulator (defines SIM_BUILD)" OFF)
set(DUALKEY_TESTPIN "T3" CACHE STRING "PB3 timing probe: T3 (TIM3 tick), T7 (OLED), T15 (unlock), T23 (UART DMA), NONE")
set_property(CACHE DUALKEY_TESTPIN PROPERTY STRINGS T3 T7 T15 T23 NONE)
option(DUALKEY_DEMO_BSP "Step B bring-up demo loop instead of the application" OFF)

option(DUALKEY_KEYLOG "T-2 bench build ONLY: sends every key value over UART (breaks NFR-8)" OFF)
if(DUALKEY_KEYLOG AND (DUALKEY_DEMO_BSP OR CMAKE_BUILD_TYPE STREQUAL "Release"))
  message(FATAL_ERROR "DUALKEY_KEYLOG prints key values: not allowed in demo or release builds")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# NFR-9 budget (T-22)
set(DUALKEY_FLASH_MAX 49152)  # 48 KB
set(DUALKEY_RAM_MAX   16384)  # 16 KB (static data + stack reserve)

set(MCU_FLAGS -mcpu=cortex-m3 -mthumb -mfloat-abi=soft)
set(LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/linker/STM32F103C8Tx_FLASH.ld)

add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -fno-common
                    $<$<CONFIG:Debug>:-Og> $<$<CONFIG:Debug>:-g3>
                    $<$<CONFIG:Release>:-Os> $<$<CONFIG:Release>:-g>)
add_compile_definitions(STM32F103xB USE_HAL_DRIVER HSE_VALUE=8000000U
                        $<$<CONFIG:Debug>:DUALKEY_DEBUG=1>
                        $<$<BOOL:${DUALKEY_SIM}>:SIM_BUILD=1>
                        DUALKEY_FW_VERSION="${PROJECT_VERSION}"
                        DUALKEY_TESTPIN=TESTPIN_${DUALKEY_TESTPIN}
                        $<$<BOOL:${DUALKEY_DEMO_BSP}>:DUALKEY_DEMO_BSP=1>
                        $<$<BOOL:${DUALKEY_KEYLOG}>:DUALKEY_KEYLOG=1>)

set(CMSIS_INC
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F1xx/Include)
set(HAL_INC ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32F1xx_HAL_Driver/Inc)
set(CORE_INC ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc)

# ---------------------------------------------------------------------------
# Third-party: STM32CubeF1 HAL (BSD-3-Clause). Only RCC/CORTEX/GPIO/SPI/I2C/UART
# (+ DMA, needed by the SPI/I2C/UART handles). Compiled with warnings off because
# it is vendored, unmodified code; our own code below is built with -Werror.
# ---------------------------------------------------------------------------
add_library(stm32_hal STATIC
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_rcc.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_rcc_ex.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_cortex.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_gpio.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_gpio_ex.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_dma.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_spi.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_i2c.c
    Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_uart.c
    Core/Src/system_stm32f1xx.c)
target_include_directories(stm32_hal SYSTEM PUBLIC ${CORE_INC} ${HAL_INC} ${CMSIS_INC})
target_compile_options(stm32_hal PRIVATE -w)
set_target_properties(stm32_hal PROPERTIES C_EXTENSIONS ON)

# ---------------------------------------------------------------------------
# Own code: strict warnings, warnings are errors.
# ---------------------------------------------------------------------------
set(DUALKEY_SOURCES
    Core/Src/i2c1.c
    Core/Src/main.c
    Core/Src/spi1.c
    Core/Src/stm32f1xx_it.c
    Core/Src/stm32f1xx_hal_msp.c
    Core/Src/usart1.c
    Core/Src/time_base.c
    Core/Src/crt_min.c
    bsp/adc1.c
    bsp/afio.c
    bsp/clock.c
    bsp/crc_hw.c
    bsp/exti.c
    bsp/flash_hw.c
    bsp/gpio.c
    bsp/irq_cm3.c
    bsp/iwdg.c
    bsp/pwm_tim1.c
    bsp/pwm_tim2.c
    bsp/reset_cause.c
    bsp/stack_mark.c
    bsp/testpin.c
    bsp/tick_tim3.c
    bsp/usart1_io.c
    bsp/ts_tim4.c
    devices/buzzer.c
    devices/font5x7.c
    devices/keypad.c
    devices/leds.c
    devices/mfrc522.c
    devices/oled_fb.c
    devices/servo.c
    devices/ssd1306.c
    app/access_fsm.c
    app/auth.c
    app/event_queue.c
    app/iso14443a.c
    app/key_debounce.c
    app/line_rx.c
    app/protocol.c
    app/supply_mon.c
    app/tx_queue.c
    app/user_store.c
    app/uart_cmd.c
    app/ui_text.c
    startup/startup_stm32f103xb.s)

# Behaviour on top of main.c (Core/Inc/runner.h): exactly one of the two.
if(DUALKEY_DEMO_BSP)
  list(APPEND DUALKEY_SOURCES Core/Src/demo_bsp.c)
else()
  list(APPEND DUALKEY_SOURCES Core/Src/app_run.c)
endif()

add_executable(dualkey ${DUALKEY_SOURCES})
set_target_properties(dualkey PROPERTIES SUFFIX ".elf")
target_include_directories(dualkey PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/app
    ${CMAKE_CURRENT_SOURCE_DIR}/ports
    ${CMAKE_CURRENT_SOURCE_DIR}/bsp
    ${CMAKE_CURRENT_SOURCE_DIR}/devices)
target_link_libraries(dualkey PRIVATE stm32_hal)
target_compile_options(dualkey PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wshadow -Wdouble-promotion -Wconversion
                            -Wstrict-prototypes -Werror>)
set_source_files_properties(startup/startup_stm32f103xb.s PROPERTIES
    COMPILE_OPTIONS "-x;assembler-with-cpp")
target_link_options(dualkey PRIVATE
    ${MCU_FLAGS}
    -T${LINKER_SCRIPT}
    --specs=nano.specs -nostartfiles   # entry = Reset_Handler; see Core/Src/crt_min.c
    -Wl,--gc-sections
    -Wl,-Map=$<TARGET_FILE_DIR:dualkey>/dualkey.map,--cref
    -Wl,--print-memory-usage
    -Wl,--fatal-warnings)
set_target_properties(dualkey PROPERTIES LINK_DEPENDS ${LINKER_SCRIPT})

add_custom_command(TARGET dualkey POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:dualkey> $<TARGET_FILE_DIR:dualkey>/dualkey.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:dualkey> $<TARGET_FILE_DIR:dualkey>/dualkey.hex
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:dualkey>
    COMMAND ${CMAKE_COMMAND} -DSIZE_TOOL=${CMAKE_SIZE} -DELF=$<TARGET_FILE:dualkey>
            -DFLASH_MAX=${DUALKEY_FLASH_MAX} -DRAM_MAX=${DUALKEY_RAM_MAX}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/size_check.cmake
    COMMENT "objcopy .bin/.hex, size, NFR-9 budget check"
    VERBATIM)
