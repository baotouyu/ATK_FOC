cmake_minimum_required(VERSION 3.20)
project(hello_world LANGUAGES C ASM)

if(NOT CMAKE_CROSSCOMPILING OR NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "Configure with -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake")
endif()

set(linker_script "${CMAKE_CURRENT_SOURCE_DIR}/stm32f407ig.ld")
add_executable(hello_world src/startup.S src/main.c)
set_target_properties(hello_world PROPERTIES
    SUFFIX ".elf"
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO
    LINK_DEPENDS "${linker_script}"
)
target_compile_options(hello_world PRIVATE
    -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
    $<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra;-ffreestanding;-ffunction-sections;-fdata-sections>
)
target_link_options(hello_world PRIVATE
    -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -nostdlib
    "-T${linker_script}" -Wl,--gc-sections -Wl,-Map=hello_world.map
)
add_custom_command(TARGET hello_world POST_BUILD
    BYPRODUCTS hello_world.bin hello_world.hex
    COMMAND "${ARM_OBJCOPY}" -O binary $<TARGET_FILE:hello_world> hello_world.bin
    COMMAND "${ARM_OBJCOPY}" -O ihex $<TARGET_FILE:hello_world> hello_world.hex
    COMMAND "${ARM_SIZE}" $<TARGET_FILE:hello_world>
    VERBATIM
)
