
set(CMAKE_SYSTEM_NAME               Generic)
set(CMAKE_SYSTEM_PROCESSOR          arm)
#set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
# ★ 强制指定工具链根目录
set(TOOLCHAIN_ROOT "G:/gcc_toolchain/arm-gnu-toolchain-15.2.rel1-mingw-w64-i686-arm-none-eabi")

# ★ 在 project() 之前设置编译器（强制，不可覆盖）
set(CMAKE_C_COMPILER    ${TOOLCHAIN_ROOT}/bin/arm-none-eabi-gcc.exe     CACHE FILEPATH "" FORCE)
set(CMAKE_CXX_COMPILER  ${TOOLCHAIN_ROOT}/bin/arm-none-eabi-g++.exe     CACHE FILEPATH "" FORCE)
set(CMAKE_ASM_COMPILER  ${TOOLCHAIN_ROOT}/bin/arm-none-eabi-gcc.exe     CACHE FILEPATH "" FORCE)

set(CMAKE_OBJCOPY       ${TOOLCHAIN_ROOT}/bin/arm-none-eabi-objcopy.exe)
set(CMAKE_SIZE          ${TOOLCHAIN_ROOT}/bin/arm-none-eabi-size.exe)
set(CMAKE_LINKER        ${TOOLCHAIN_ROOT}/bin/arm-none-eabi-g++.exe)

set(CMAKE_EXECUTABLE_SUFFIX_ASM     ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C       ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX     ".elf")
# ★ 防止 CMake 去找系统的头文件/库
set(CMAKE_FIND_ROOT_PATH            ${TOOLCHAIN_ROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# Must be set before project() to avoid compiler detection attempts on the host
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# MCU specific flags
set(TARGET_FLAGS "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${TARGET_FLAGS} -Wall -fdata-sections -ffunction-sections -fstack-usage")
set(CMAKE_ASM_FLAGS "${TARGET_FLAGS} -x assembler-with-cpp -MMD -MP")

# The cyclomatic-complexity parameter must be defined for the Cyclomatic complexity feature in STM32CubeIDE to work.
# However, most GCC toolchains do not support this option, which causes a compilation error; for this reason, the feature is disabled by default.
# set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fcyclomatic-complexity")

set(CMAKE_C_FLAGS_DEBUG "-Og -g2")
set(CMAKE_C_FLAGS_RELEASE "-Os -g0")
set(CMAKE_CXX_FLAGS_DEBUG "-Og -g2")
set(CMAKE_CXX_FLAGS_RELEASE "-Os -g0")

# CXX flags: start from TARGET_FLAGS (not the already-appended CMAKE_C_FLAGS) to avoid doubling C flags
set(CMAKE_CXX_FLAGS "${TARGET_FLAGS} -Wall -fdata-sections -ffunction-sections -fno-rtti -fno-exceptions -fno-threadsafe-statics")

# Linker flags: shared base only; each target appends its own -T linker script
set(CMAKE_EXE_LINKER_FLAGS "${TARGET_FLAGS} --specs=nano.specs -Wl,--gc-sections -Wl,--print-memory-usage")


