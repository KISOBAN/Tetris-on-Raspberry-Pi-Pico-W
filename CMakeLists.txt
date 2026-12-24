cmake_minimum_required(VERSION 3.13)

# Pull in Pico SDK
include(/home/kiso/Documents/raspberrypi/pet/pico-sdk/pico_sdk_init.cmake)
include(/home/kiso/Documents/raspberrypi/pet/FreeRTOS_Kernel_import.cmake)
project(test C CXX ASM)

add_library(freertos_config INTERFACE)

target_include_directories(freertos_config
    INTERFACE
    "../include"
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffunction-sections -fdata-sections -Wl,--gc-sections") #garbage collection
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-error=unused-variable")
# Initialize the Pico SDK
pico_sdk_init()

add_subdirectory(FreeRTOS-Kernel)

target_compile_options(freertos_kernel PRIVATE
    ### Gnu/Clang C Options
    $<$<COMPILE_LANG_AND_ID:C,GNU>:-fdiagnostics-color=always>
    $<$<COMPILE_LANG_AND_ID:C,Clang>:-fcolor-diagnostics>

    $<$<COMPILE_LANG_AND_ID:C,Clang,GNU>:-Wall>
    $<$<COMPILE_LANG_AND_ID:C,Clang,GNU>:-Wextra>
    $<$<COMPILE_LANG_AND_ID:C,Clang,GNU>:-Wpedantic>
    $<$<COMPILE_LANG_AND_ID:C,Clang,GNU>:-Werror>
    $<$<COMPILE_LANG_AND_ID:C,Clang,GNU>:-Wconversion>
    $<$<COMPILE_LANG_AND_ID:C,Clang>:-Weverything>

    # Suppressions required to build clean with clang.
    $<$<COMPILE_LANG_AND_ID:C,Clang>:-Wno-unused-macros>
    $<$<COMPILE_LANG_AND_ID:C,Clang>:-Wno-padded>
    $<$<COMPILE_LANG_AND_ID:C,Clang>:-Wno-missing-variable-declarations>
    $<$<COMPILE_LANG_AND_ID:C,Clang>:-Wno-covered-switch-default>
    $<$<COMPILE_LANG_AND_ID:C,Clang>:-Wno-cast-align> )
    
# === Your executable ===
add_executable(test
    test.c ssd1306/ssd1306.c  FreeRTOS-Kernel/tasks.c FreeRTOS-Kernel/timers.c FreeRTOS-Kernel/queue.c
)



set( FREERTOS_HEAP "4" CACHE STRING "" FORCE)
# Select the native compile PORT
set( FREERTOS_PORT "GCC_POSIX" CACHE STRING "" FORCE)
# Select the cross-compile PORT
if (CMAKE_CROSSCOMPILING)
  set(FREERTOS_PORT "GCC_RP2040" CACHE STRING "" FORCE)
endif()


target_include_directories(test PRIVATE ${PROJECT_SOURCE_DIR}/ssd1306 
					${PROJECT_SOURCE_DIR}/ble 
			                ${CMAKE_CURRENT_LIST_DIR}/../config # for common btstack config
			                ${PROJECT_SOURCE_DIR}/include
			                ${PROJECT_SOURCE_DIR}/FreeRTOS-Kernel/include
			                 ${PROJECT_SOURCE_DIR}/FreeRTOS-Kernel/Source/portable/ThirdParty/GCC/RP2040/include)
			                
			                			

target_link_libraries(test freertos_kernel freertos_config)



# Link libraries
target_link_libraries(test
    pico_stdlib
    hardware_i2c     # or hardware_spi depending on your display
    hardware_irq
    hardware_pwm
    pico_btstack_ble
    pico_btstack_cyw43
    pico_cyw43_arch_none
    hardware_adc
    pico_multicore
    hardware_irq
    pico_sync
    pico_runtime_init
)  


# Enable USB output (optional)
# Create UF2 file
pico_add_extra_outputs(test)
