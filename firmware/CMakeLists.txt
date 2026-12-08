cmake_minimum_required(VERSION 3.20)
project(atk_foc LANGUAGES C ASM)

if(NOT CMAKE_CROSSCOMPILING OR NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "Configure with -DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake")
endif()

set(linker_script "${CMAKE_CURRENT_SOURCE_DIR}/stm32f407ig.ld")
set(spl_root "${CMAKE_CURRENT_SOURCE_DIR}/Libraries")
set(spl_driver "${spl_root}/STM32F4xx_StdPeriph_Driver")
add_executable(atk_foc
    main.c
    system_stm32f4xx.c
    "${spl_root}/CMSIS/startup_stm32f40_41xxx.s"
    "${spl_driver}/src/misc.c"
)
# Peripherals present on the STM32F407IGT6.
foreach(peripheral IN ITEMS
    adc can crc dac dbgmcu dcmi dma exti flash fsmc gpio i2c iwdg
    pwr rcc rng rtc sdio spi syscfg tim usart wwdg
)
    target_sources(atk_foc PRIVATE "${spl_driver}/src/stm32f4xx_${peripheral}.c")
endforeach()
target_compile_definitions(atk_foc PRIVATE STM32F40_41xxx USE_STDPERIPH_DRIVER ARM_MATH_CM4)
target_include_directories(atk_foc PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(atk_foc SYSTEM PRIVATE
    "${spl_driver}/inc" "${spl_root}/CMSIS" "${spl_root}/DSP"
)
target_link_libraries(atk_foc PRIVATE "${spl_root}/DSP/libarm_cortexM4l_math.a" m c gcc)
set_target_properties(atk_foc PROPERTIES
    SUFFIX ".elf"
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO
    LINK_DEPENDS "${linker_script}"
)
target_compile_options(atk_foc PRIVATE
    -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
    $<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra;-ffreestanding;-ffunction-sections;-fdata-sections>
)
target_link_options(atk_foc PRIVATE
    -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -nostdlib
    "-T${linker_script}" -Wl,--gc-sections -Wl,-Map=atk_foc.map
)
add_custom_command(TARGET atk_foc POST_BUILD
    BYPRODUCTS atk_foc.bin atk_foc.hex
    COMMAND "${ARM_OBJCOPY}" -O binary $<TARGET_FILE:atk_foc> atk_foc.bin
    COMMAND "${ARM_OBJCOPY}" -O ihex $<TARGET_FILE:atk_foc> atk_foc.hex
    COMMAND "${ARM_SIZE}" $<TARGET_FILE:atk_foc>
    VERBATIM
)
