# ── 输出目录 ────────────────────────────────────────────────────────────────
# 所有 .a 静态库 → out/<board>/bootloader|app/libs/
set(LIBRARY_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/out/${PROJECT_BOARD_NAME}/${COMPILE_OPTION}/libs)

# 所有可执行文件（.elf）→ out/<board>/bootloader|app/bin/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/out/${PROJECT_BOARD_NAME}/${COMPILE_OPTION}/bin)

message(STATUS "COMPILE_OPTION      = ${COMPILE_OPTION}")
message(STATUS "PROJECT_BOARD_NAME  = ${PROJECT_BOARD_NAME}")
message(STATUS "Output bin  -> ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
message(STATUS "Output libs -> ${LIBRARY_OUTPUT_PATH}")

# ── C 语言标准 ───────────────────────────────────────────────────────────────
set(CMAKE_C_STANDARD          11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS        ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# ── 公共编译宏 ───────────────────────────────────────────────────────────────
# PROJECT_BOARD_NAME 来自 board_select_config.cmake（Python 通过 -D 注入）
# 例如：USE_HAL_DRIVER  STM32F407xx
set(COMMON_COMPILE_DEFINITIONS
    USE_HAL_DRIVER
    __GNUC__
    ${PROJECT_BOARD_NAME}
)

# ── 公共编译选项 ─────────────────────────────────────────────────────────────
# 注意：-mcpu / -mthumb / -mfpu / -mfloat-abi 已经在 toolchain 的 CMAKE_C_FLAGS 里，
# 不要在这里重复。
set(COMMON_COMPILE_OPTIONS
    -ffunction-sections
    -fdata-sections
    -Wall
)
