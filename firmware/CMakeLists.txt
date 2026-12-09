cmake_minimum_required(VERSION 3.20)
project(atk_foc LANGUAGES C ASM)

if(NOT CMAKE_CROSSCOMPILING OR NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "Configure with -DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake")
endif()

set(linker_script "${CMAKE_CURRENT_SOURCE_DIR}/stm32f407ig.ld")
set(observer_choices EMF_PLL SMO FLUX EKF HFI)
set(ATK_OBSERVER EMF_PLL CACHE STRING "按键运行使用的无感观测器")
set_property(CACHE ATK_OBSERVER PROPERTY STRINGS ${observer_choices})
list(FIND observer_choices "${ATK_OBSERVER}" observer_index)
if(observer_index EQUAL -1)
    message(FATAL_ERROR "ATK_OBSERVER must be one of: ${observer_choices}")
endif()
math(EXPR observer_id "${observer_index} + 1")
message(STATUS "ATK_OBSERVER=${ATK_OBSERVER}")
set(spl_root "${CMAKE_CURRENT_SOURCE_DIR}/Libraries")
set(spl_driver "${spl_root}/STM32F4xx_StdPeriph_Driver")
add_executable(atk_foc
    main.c
    firewater.c
    control/if_control.c
    control/generated/AtkIfControl.c
    platform/stm32f407.c
    platform/stm32f407_motor.c
    system_stm32f4xx.c
    "${spl_root}/CMSIS/startup_stm32f40_41xxx.s"
    "${spl_driver}/src/misc.c"
)
set_source_files_properties(platform/stm32f407_motor.c firewater.c PROPERTIES COMPILE_OPTIONS "-O2")
file(GLOB observer_sources CONFIGURE_DEPENDS "control/observers/generated/*.c")
string(TOLOWER "${ATK_OBSERVER}" observer_file)
set(selected_source control/observers/online_${observer_file}.c)
if(ATK_OBSERVER STREQUAL HFI)
    list(APPEND selected_source control/observers/online_emf_pll.c)
endif()
target_compile_definitions(atk_foc PRIVATE ATK_OBSERVER_ID=${observer_id} ATK_OBSERVER_NAME="${ATK_OBSERVER}")
target_sources(atk_foc PRIVATE ${selected_source})
set_source_files_properties(${selected_source} PROPERTIES COMPILE_OPTIONS "-O2;-fhosted;-fno-math-errno")
target_sources(atk_foc PRIVATE control/observers/observer_bench.c control/observers/live_pll.c control/observers/key_pll.c ${observer_sources})
set_source_files_properties(control/observers/observer_bench.c control/observers/live_pll.c control/observers/key_pll.c ${observer_sources} PROPERTIES COMPILE_OPTIONS "-O2")
set_source_files_properties(control/if_control.c control/generated/AtkIfControl.c
    PROPERTIES COMPILE_OPTIONS "-O2;-ffp-contract=off")
# 快环使用 GCC 的单精度数学内建，允许直接发出 VABS / VSQRT；控制器不读取 errno。
set_property(SOURCE control/generated/AtkIfControl.c platform/stm32f407_motor.c
    APPEND PROPERTY COMPILE_OPTIONS "-fhosted;-fno-math-errno")
set_property(SOURCE control/generated/AtkIfControl.c APPEND PROPERTY COMPILE_OPTIONS
    "-include" "control/if_math.h")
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
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=softfp
    $<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra;-ffreestanding;-ffunction-sections;-fdata-sections>
)
target_link_options(atk_foc PRIVATE
    -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=softfp -nostdlib
    "-T${linker_script}" -Wl,--gc-sections -Wl,-Map=atk_foc.map
    -Wl,--undefined=if_control_start
)
add_custom_command(TARGET atk_foc POST_BUILD
    BYPRODUCTS atk_foc.bin atk_foc.hex
    COMMAND "${ARM_OBJCOPY}" -O binary $<TARGET_FILE:atk_foc> atk_foc.bin
    COMMAND "${ARM_OBJCOPY}" -O ihex $<TARGET_FILE:atk_foc> atk_foc.hex
    COMMAND "${ARM_SIZE}" $<TARGET_FILE:atk_foc>
    VERBATIM
)
