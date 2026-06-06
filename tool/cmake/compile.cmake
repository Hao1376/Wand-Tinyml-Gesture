# ── 输出目录 ────────────────────────────────────────────────────────────────
# 所有 .a 静态库 → out/<board>/bootloader|app/libs/
set(LIBRARY_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/out/${PROJECT_BOARD_NAME}/${COMPILE_OPTION}/libs)
set(OUTPUT_DIR ${CMAKE_SOURCE_DIR}/out/${CMAKE_BOARD_NAME}/final_output)
# 所有可执行文件（.elf）→ out/<board>/bootloader|app/bin/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/out/${PROJECT_BOARD_NAME}/${COMPILE_OPTION}/bin)

message(STATUS "COMPILE_OPTION      = ${COMPILE_OPTION}")
message(STATUS "PROJECT_BOARD_NAME  = ${PROJECT_BOARD_NAME}")
message(STATUS "Output bin  -> ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
message(STATUS "Output libs -> ${LIBRARY_OUTPUT_PATH}")

# ── C 语言标准 ───────────────────────────────────────────────────────────────
set(CMAKE_C_STANDARD          17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS        ON)
set(CMAKE_CXX_STANDARD          17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS        ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# ── 设置编译工具链 ───────────────────────────────────────────────────────────────
set(CMAKE_CXX_FLAGS "${TARGET_FLAGS} -Wall -fdata-sections -ffunction-sections -fno-rtti -fno-exceptions -fno-threadsafe-statics")

# 自动查找 C++ 标准库 include 路径（解决 <cstddef> 等头文件找不到的问题）
execute_process(
    COMMAND ${TOOLCHAIN_PREFIX}g++ -print-file-name=include
    OUTPUT_VARIABLE _GCC_CXX_INCLUDE_DIR
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(_GCC_CXX_INCLUDE_DIR AND EXISTS "${_GCC_CXX_INCLUDE_DIR}")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -isystem \"${_GCC_CXX_INCLUDE_DIR}\"")
endif()


# ── 公共编译宏 ───────────────────────────────────────────────────────────────
# PROJECT_BOARD_NAME 来自 board_select_config.cmake（Python 通过 -D 注入）
# 例如：USE_HAL_DRIVER  STM32F407xx
set(COMMON_COMPILE_DEFINITIONS
    USE_HAL_DRIVER
    ${PROJECT_BOARD_NAME}
)

# ── 公共编译选项 ─────────────────────────────────────────────────────────────
# 注意：-mcpu / -mthumb / -mfpu / -mfloat-abi 已经在 toolchain 的 CMAKE_C_FLAGS 里，
# 不要在这里重复。
set(COMMON_COMPILE_OPTIONS
    # 只有编译 C++ 代码时，才关闭 RTTI
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${OUTPUT_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${OUTPUT_DIR})