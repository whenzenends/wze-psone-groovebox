# Modified by WhenZenEnds for WZE Link (2026), from PicoMemcard v1.0.0 by dangiu. GPL v3. Changes: see WZE-LINK.md.
cmake_minimum_required(VERSION 3.13)

# WZE Link 0.3 needs TinyUSB 0.21+ (USB MIDI host). Point PICO_TINYUSB_PATH at it, e.g.
#   PICO_TINYUSB_PATH=~/pico/tinyusb-0.21  (git clone https://github.com/hathach/tinyusb, commit f2710fc)
include(pico_sdk_import.cmake)

project(picomemcard_project C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

add_executable(PicoMemcard)
# WZE Link: the bus code at full speed, the rest small (card storage starts at 0x10014000)
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/memcard_simulator.c PROPERTIES COMPILE_OPTIONS "-O3")

pico_set_linker_script(PicoMemcard ${CMAKE_SOURCE_DIR}/memmap.ld)
pico_generate_pio_header(PicoMemcard ${CMAKE_CURRENT_LIST_DIR}/psxSPI.pio)
pico_generate_pio_header(PicoMemcard ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)


# Example source
target_sources(PicoMemcard PUBLIC
    ${CMAKE_SOURCE_DIR}/src/led.c
    ${CMAKE_SOURCE_DIR}/src/lfs_disk.c
    ${CMAKE_SOURCE_DIR}/src/lfs_flash_handler.c
    ${CMAKE_SOURCE_DIR}/src/main.c
    ${CMAKE_SOURCE_DIR}/src/memcard_simulator.c
    ${CMAKE_SOURCE_DIR}/src/memory_card.c
    ${CMAKE_SOURCE_DIR}/src/midi_in.c
    ${CMAKE_SOURCE_DIR}/src/usb_midi_host.c
    ${CMAKE_SOURCE_DIR}/littlefs/lfs.c
    ${CMAKE_SOURCE_DIR}/littlefs/lfs_util.c
)

# Example include
target_include_directories(PicoMemcard PUBLIC
    ${CMAKE_SOURCE_DIR}/inc
    ${CMAKE_SOURCE_DIR}/littlefs
)

pico_enable_stdio_uart(PicoMemcard 0)	# enable only UART stdio

target_link_libraries(PicoMemcard pico_stdlib pico_multicore pico_time hardware_flash hardware_pio hardware_uart tinyusb_host)

pico_add_extra_outputs(PicoMemcard)