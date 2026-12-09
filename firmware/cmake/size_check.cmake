# DualKey - post-build memory budget check (NFR-9, T-22).
# Origin: own.
# Usage: cmake -DSIZE_TOOL=<arm-none-eabi-size> -DELF=<file.elf>
#              -DFLASH_MAX=<bytes> -DRAM_MAX=<bytes> -P size_check.cmake
# Flash = .text + .data (the .data initialisers live in flash).
# RAM   = .data + .bss; the linker script reserves the stack inside .bss-type
#         NOLOAD section ._user_stack, so "bss" from `size -B` already includes it.

execute_process(COMMAND ${SIZE_TOOL} -B ${ELF}
                OUTPUT_VARIABLE out RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "size_check: '${SIZE_TOOL}' failed on ${ELF}")
endif()

# Second line: "   text    data     bss     dec     hex filename"
string(REGEX MATCH "\n[ \t]*([0-9]+)[ \t]+([0-9]+)[ \t]+([0-9]+)" _m "${out}")
if(NOT _m)
  message(FATAL_ERROR "size_check: cannot parse size output:\n${out}")
endif()
set(text ${CMAKE_MATCH_1})
set(data ${CMAKE_MATCH_2})
set(bss  ${CMAKE_MATCH_3})
math(EXPR flash "${text} + ${data}")
math(EXPR ram   "${data} + ${bss}")

message(STATUS "NFR-9 budget: flash ${flash} / ${FLASH_MAX} B, RAM (incl. stack) ${ram} / ${RAM_MAX} B")
if(flash GREATER FLASH_MAX)
  message(FATAL_ERROR "NFR-9 violated: flash ${flash} B > ${FLASH_MAX} B")
endif()
if(ram GREATER RAM_MAX)
  message(FATAL_ERROR "NFR-9 violated: RAM ${ram} B > ${RAM_MAX} B")
endif()
