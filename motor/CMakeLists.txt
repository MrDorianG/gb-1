cmake_minimum_required(VERSION 3.20)
project(gb1_motor CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
add_compile_options(/utf-8)
add_compile_definitions(_CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES)

# La parte de Dexed que genera el sonido. Ver dexed/LEEME.md
set(MSFA msfa/dx7note.cc msfa/env.cc msfa/exp2.cc msfa/fm_core.cc msfa/fm_op_kernel.cc msfa/freqlut.cc
	msfa/lfo.cc msfa/pitchenv.cc msfa/porta.cpp msfa/sin.cc engine/EngineMkI.cpp)
list(TRANSFORM MSFA PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/dexed/" OUTPUT_VARIABLE PROPIO)
add_library(dexed STATIC ${PROPIO})
target_include_directories(dexed SYSTEM PUBLIC dexed dexed/sustitutos)
target_compile_options(dexed PRIVATE /w)

# Drive y Filter, de Surge (GPL v3). sst-filters primero: su sst/utilities/globals.h trae todo lo del otro
set(SST "${CMAKE_CURRENT_SOURCE_DIR}/../terceros")
add_library(surge STATIC src/surge.cpp)
target_include_directories(surge SYSTEM PRIVATE "${SST}/sst-filters/include" "${SST}/sst-waveshapers/include" "${SST}/sst-basic-blocks/include")
target_compile_options(surge PRIVATE /w /Zc:__cplusplus)
target_compile_definitions(surge PRIVATE SIMDE_UNAVAILABLE)	# en x86 usa las instrucciones del procesador: no hace falta SIMDe

add_library(gb1 STATIC src/voz.cpp src/lado.cpp src/cadena.cpp src/modulacion.cpp src/motor.cpp)
target_include_directories(gb1 PUBLIC src)
target_link_libraries(gb1 PRIVATE dexed surge)
target_compile_options(gb1 PRIVATE /W4)

add_executable(gb1_consola src/consola.cpp)
target_link_libraries(gb1_consola PRIVATE gb1)

enable_testing()
add_executable(prueba_motor pruebas/prueba_motor.cpp)
target_link_libraries(prueba_motor PRIVATE gb1)
add_test(NAME motor COMMAND prueba_motor)
add_executable(prueba_efectos pruebas/prueba_efectos.cpp)
target_link_libraries(prueba_efectos PRIVATE gb1)
add_test(NAME efectos COMMAND prueba_efectos)
add_executable(prueba_modulacion pruebas/prueba_modulacion.cpp)
target_link_libraries(prueba_modulacion PRIVATE gb1)
add_test(NAME modulacion COMMAND prueba_modulacion)
add_executable(prueba_filtro pruebas/prueba_filtro.cpp)
target_link_libraries(prueba_filtro PRIVATE gb1)
add_test(NAME filtro COMMAND prueba_filtro)

# Contra el código original, si está la copia de referencia
set(REF "${CMAKE_CURRENT_SOURCE_DIR}/../referencia/dexed" CACHE PATH "Copia de Dexed 1.1.1")
if(EXISTS "${REF}/assets/builtin_pgm.zip")
	file(ARCHIVE_EXTRACT INPUT "${REF}/assets/builtin_pgm.zip" DESTINATION "${CMAKE_BINARY_DIR}/bancos")
	set(BANCO "${CMAKE_BINARY_DIR}/bancos/Dexed_01.syx")
	list(TRANSFORM MSFA PREPEND "${REF}/source/" OUTPUT_VARIABLE ORIGINAL)
	add_executable(referencia pruebas/referencia.cpp ${ORIGINAL})
	target_include_directories(referencia PRIVATE pruebas/sustitutos dexed/sustitutos "${REF}/source")
	target_compile_options(referencia PRIVATE /w)
	add_executable(comparar pruebas/comparar.cpp)
	target_link_libraries(comparar PRIVATE gb1)

	add_test(NAME toca_dexed COMMAND referencia "${BANCO}" dexed.raw)
	add_test(NAME toca_gb1 COMMAND comparar "${BANCO}" gb1.raw)
	add_test(NAME igual_a_dexed COMMAND ${CMAKE_COMMAND} -E compare_files dexed.raw gb1.raw)
	set_tests_properties(toca_dexed toca_gb1 PROPERTIES FIXTURES_SETUP guion)
	set_tests_properties(igual_a_dexed PROPERTIES FIXTURES_REQUIRED guion)
endif()
