add_executable(gpico
    src/main.cpp
    src/sh1106_i2c.c
    src/keymatrix.c
    src/dsp.c
    src/ui.c
    src/pitch.c
    src/tinycl.cpp
    src/usbmain.c
    src/usb_descriptors.c
    src/waves.c
)

target_include_directories(gpico PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/src
)

target_link_libraries(gpico
    pico_stdlib
    hardware_i2c
    hardware_adc
    hardware_pwm
    hardware_dma
    hardware_timer
    hardware_flash
    hardware_sync
    pico_multicore
)

# create map/bin/hex file etc.
pico_add_extra_outputs(gpico)

# Allow stdio to USB
pico_enable_stdio_usb(gpico 0)
