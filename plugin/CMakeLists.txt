# El plugin: VST3 y standalone. El sinte está en ../motor; acá sólo está lo que lo une a JUCE.
cmake_minimum_required(VERSION 3.22)
project(gb1_plugin VERSION 0.9.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)

add_subdirectory(../motor motor EXCLUDE_FROM_ALL)
# JUCE 7.0.10, usado bajo GPL v3, sin modificar
set(JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../terceros/JUCE" CACHE PATH "Copia de JUCE 7")
add_subdirectory("${JUCE}" juce EXCLUDE_FROM_ALL)

# Los dos códigos identifican al plugin en los proyectos guardados: no se cambian nunca
juce_add_plugin(GB1
	COMPANY_NAME "Garyware"
	PRODUCT_NAME "GB-1"
	BUNDLE_ID "ar.garyware.gb1"
	PLUGIN_MANUFACTURER_CODE Ejdx
	PLUGIN_CODE Gb01
	FORMATS VST3 Standalone
	IS_SYNTH TRUE
	NEEDS_MIDI_INPUT TRUE
	EDITOR_WANTS_KEYBOARD_FOCUS FALSE
	VST3_CATEGORIES Instrument Synth
	VST3_AUTO_MANIFEST FALSE
	COPY_PLUGIN_AFTER_BUILD FALSE)

file(GLOB GB1_formas CONFIGURE_DEPENDS fabrica/formas/*.gbshape)	# las de LFO que vienen con el plugin
file(GLOB GB1_performances CONFIGURE_DEPENDS fabrica/performances/*.gb1)	# y las performances
juce_add_binary_data(GB1_letras SOURCES ${GB1_formas} ${GB1_performances}
	fuentes/Barlow-500.ttf fuentes/Barlow-Italic-500.ttf fuentes/BarlowCondensed-600.ttf fuentes/BarlowCondensed-700.ttf
	"fabrica/EP Flanger.gb1"	# la performance con la que arranca un plugin nuevo; también está en la lista
	"fabrica/GB-1 Factory.syx" "fabrica/GB-1 Digital 90.syx" "fabrica/GB-1 Oddities.syx")	# los cartuchos que vienen con el plugin
target_sources(GB1 PRIVATE src/controlvoz.cpp src/modulador.cpp src/procesador.cpp src/controles.cpp src/biblioteca.cpp src/presets.cpp src/edicion.cpp src/efectos.cpp src/compresor.cpp src/foco.cpp src/asignar.cpp src/placamod.cpp src/matriz.cpp src/ventana.cpp)
target_compile_definitions(GB1 PUBLIC
	JUCE_WEB_BROWSER=0
	JUCE_USE_CURL=0
	JUCE_VST3_CAN_REPLACE_VST2=0
	JUCE_DISPLAY_SPLASH_SCREEN=0)	# JUCE 7 lo permite porque el proyecto es GPL v3
target_link_libraries(GB1
	PRIVATE gb1 GB1_letras juce::juce_audio_utils
	PUBLIC juce::juce_recommended_config_flags)
if(MSVC)
	target_compile_options(GB1 PRIVATE /utf-8 /W4 /wd4100)
endif()

# Carga el VST3 ya compilado, como lo haría un DAW
add_executable(prueba_plugin tests/prueba_plugin.cpp)
target_compile_definitions(prueba_plugin PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1
	JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(prueba_plugin PRIVATE juce::juce_audio_processors juce::juce_audio_utils juce::juce_recommended_config_flags)
target_compile_options(prueba_plugin PRIVATE /utf-8)

# Las mismas performances en dos versiones del plugin. Sólo se compila si se la pide: herramientas/probar.sh comparar
add_executable(comparar_performances EXCLUDE_FROM_ALL ../herramientas/comparar_performances.cpp)
target_compile_definitions(comparar_performances PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1
	JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(comparar_performances PRIVATE juce::juce_audio_processors juce::juce_audio_utils juce::juce_recommended_config_flags)
target_compile_options(comparar_performances PRIVATE /utf-8)

# Prueba la ventana y lo interno del procesador, sin pasar por un DAW
add_executable(prueba_ventana tests/prueba_ventana.cpp tests/prueba_foco.cpp tests/prueba_edicion.cpp tests/prueba_efectos_ventana.cpp tests/prueba_cartuchos.cpp tests/prueba_presets.cpp tests/prueba_mandos.cpp tests/prueba_modulacion_ventana.cpp)
target_compile_definitions(prueba_ventana PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(prueba_ventana PRIVATE GB1 gb1 juce::juce_audio_utils juce::juce_recommended_config_flags)
target_include_directories(prueba_ventana PRIVATE src)
target_compile_options(prueba_ventana PRIVATE /utf-8)

# Las fotos del manual. Sólo si se las pide
add_executable(fotos_manual EXCLUDE_FROM_ALL ../herramientas/fotos_manual.cpp)
target_compile_definitions(fotos_manual PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(fotos_manual PRIVATE GB1 gb1 juce::juce_audio_utils juce::juce_recommended_config_flags)
target_include_directories(fotos_manual PRIVATE src)
target_compile_options(fotos_manual PRIVATE /utf-8)

# El tamaño de la ventana, hablado con el DAW en crudo, sin JUCE en el medio
add_executable(prueba_tamano tests/prueba_tamano.cpp)
target_include_directories(prueba_tamano PRIVATE "${JUCE}/modules/juce_audio_processors/format_types/VST3_SDK")
target_compile_options(prueba_tamano PRIVATE /utf-8)

# La ventana usada al azar con audio sonando. Sólo si se la pide: herramientas/probar.sh estres
add_executable(prueba_estres EXCLUDE_FROM_ALL tests/prueba_estres.cpp)
target_compile_definitions(prueba_estres PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(prueba_estres PRIVATE GB1 gb1 juce::juce_audio_utils juce::juce_recommended_config_flags)
target_include_directories(prueba_estres PRIVATE src)
target_compile_options(prueba_estres PRIVATE /utf-8 /Zi)
target_link_options(prueba_estres PRIVATE /DEBUG)
