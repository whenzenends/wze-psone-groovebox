# WZE loader: the small program on the memory card. It plays the WhenZenEnds intro while it
# reads WZE Groovebox from WZE Link's file area (Pico flash) over the memory-card bus, then
# starts it. The intro is the Groovebox's own code, built in from ../groovebox/src.
#   -DSPEED_TEST=ON   the 14 Dec speed-test build (src/speedtest.c) instead
#   -DFAKE_AREA=/path/area.bin -DCMAKE_C_FLAGS=-DFAKE_LINK   emulator test, file area built in
cmake_minimum_required(VERSION 3.21)
project(wzeloader LANGUAGES C ASM VERSION 0.2.0)

set(GB ${PROJECT_SOURCE_DIR}/../groovebox/src)
if(SPEED_TEST)
	set(_src src/speedtest.c src/stub.s)
else()
	set(_src src/main.c src/bus.c src/stub.s
		${GB}/data/intro.c ${GB}/snd/score.c ${GB}/snd/spu.c ${GB}/snd/wavegen.c
		${GB}/gfx/gfx.c ${GB}/gfx/stroke.c ${GB}/ui/ui.c ${GB}/sys/clock.c ${GB}/sys/wze_hw.c)
endif()
if(FAKE_AREA)
	file(WRITE ${PROJECT_BINARY_DIR}/fake.s ".section .rodata.fake\n.global fake_area\n.global fake_area_end\n.balign 4\nfake_area:\n.incbin \"${FAKE_AREA}\"\nfake_area_end:\n")
	list(APPEND _src ${PROJECT_BINARY_DIR}/fake.s)
endif()
psn00bsdk_add_executable(wzeloader GPREL ${_src})
target_include_directories(wzeloader PRIVATE src ${GB})
set_source_files_properties(${_src} PROPERTIES COMPILE_OPTIONS "-Os")
