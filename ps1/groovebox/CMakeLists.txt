# WZE Groovebox 1.0 - the WZE-50 Studio's sound brain on the PSone
cmake_minimum_required(VERSION 3.21)

project(
	wzegroovebox
	LANGUAGES    C ASM
	VERSION      1.0.0
	DESCRIPTION  "WZE Groovebox 1.0: the WZE-50 Studio on the PlayStation sound chip"
)

file(GLOB_RECURSE _src CONFIGURE_DEPENDS src/*.c)
psn00bsdk_add_executable(groovebox GPREL ${_src})
target_include_directories(groovebox PRIVATE src)
target_link_options(groovebox PRIVATE "-Wl,-Map=${PROJECT_BINARY_DIR}/groovebox.ld.map")

# Size check: must fit the FreePSXBoot memory card image. Budget 96 KB, hard limit 112 KB.
add_custom_command(TARGET groovebox POST_BUILD
	COMMAND ${CMAKE_COMMAND} -DEXE=${PROJECT_BINARY_DIR}/groovebox.exe
	        -DBUDGET=98304 -DMAX=114688 -P ${PROJECT_SOURCE_DIR}/tools/size_check.cmake
	VERBATIM)

# Size: the screens and the sequencer are big switch tables -> optimise for size; the drum
# renderer keeps speed (it runs for a moment when a kit changes).
# (per source, so it comes after the SDK's own -O2)
set_source_files_properties(${_src} PROPERTIES COMPILE_OPTIONS "-Os")
set_source_files_properties(${PROJECT_SOURCE_DIR}/src/snd/drumgen.c PROPERTIES COMPILE_OPTIONS "-O2")
