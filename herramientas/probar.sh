#!/bin/bash
# Compila y prueba GB-1. Sale con 1 si algo falla.
#   probar.sh motor [filtro]   mientras se programa: el motor, o sólo las pruebas cuyo nombre lleva el filtro
#   probar.sh ventana [1|2|3]  mientras se programa: la ventana, o sólo una de sus tres partes
#   probar.sh todo             una vez, antes de instalar
#   «ventana» y «todo» avisan en Windows antes de usar el mouse y el teclado
#   probar.sh estres           GB-1 usado al azar con audio, vigilando la memoria
#   probar.sh comparar VST3_DE_ANTES [CARPETA_DE_PERFORMANCES]   cada control y el sonido, contra otra versión
cd "$(dirname "$0")/.." || exit 1
BIN=$(dirname "$(command -v cmake || ls "$LOCALAPPDATA"/Microsoft/WinGet/Packages/Kitware.CMake_*/cmake-*/bin/cmake.exe | head -1)")
SYX=bancos/Dexed_01.syx VST=build/plugin/GB1_artefacts/Release/VST3/GB-1.vst3 SALIDA=build/pruebas mal=0
mkdir -p $SALIDA

compilar() {	# carpeta y objetivos. Una a la vez: la PC tiene 8 GB
	"$BIN/cmake" -S "$1" -B "build/$1" > $SALIDA/compilar.txt 2>&1 &&
	"$BIN/cmake" --build "build/$1" --config Release ${2:+--target ${@:2}} -- -m:1 -nodeReuse:false -v:m -p:CL_MPCount=3 >> $SALIDA/compilar.txt 2>&1 && return
	echo "NO COMPILA $1"; grep -iE "error" $SALIDA/compilar.txt | sort -u | head -20; exit 1
}
ver() {	# nombre y resultado
	[ "$2" = 0 ] && echo "bien  $1" && return
	mal=1; echo "MAL   $1: $SALIDA/$1.txt"; grep -E "FALLA|\*\*\*" "$SALIDA/$1.txt"
}
avisar() { powershell -NoProfile -ExecutionPolicy Bypass -File herramientas/avisar.ps1 "$1" "$2" > /dev/null 2>&1 & }
pedir() {	# antes de usar el mouse y el teclado de la PC: avisa y da tiempo a soltarlos
	avisar "GB-1: soltá el mouse y el teclado" "En ${ESPERA:-20} segundos empieza una prueba que los usa. Dura $1."
	sleep "${ESPERA:-20}"
}
soltar() { avisar "GB-1: listo" "Ya podés usar la PC."; }
motor() {
	compilar motor
	"$BIN/ctest" --test-dir build/motor -C Release -j3 --no-tests=error --output-on-failure ${1:+-R "$1"} > $SALIDA/motor.txt 2>&1
	ver motor $?
}
parte() { build/plugin/Release/prueba_ventana.exe $SYX build/fotos "$1" > "$SALIDA/ventana$1.txt" 2>&1; }
ventana() {
	compilar plugin GB1_VST3 GB1_Standalone prueba_plugin prueba_ventana prueba_tamano
	build/plugin/Release/prueba_tamano.exe $VST/Contents/x86_64-win/GB-1.vst3 > $SALIDA/tamano.txt 2>&1; ver tamano $?
	pedir "${2:-hasta dos minutos}"
	if [ -n "$1" ]; then parte "$1"; ver "ventana$1" $?; soltar; return; fi
	parte 2 & local a=$!; parte 3 & local b=$!
	wait $a; ver ventana2 $?; wait $b; ver ventana3 $?
	parte 1; ver ventana1 $?	# sola: usa el mouse y el teclado de Windows
	[ -n "$2" ] || soltar
}

case "$1" in
motor) motor "$2" ;;
ventana) ventana "$2" ;;
todo)
	motor; ventana "" "unos tres minutos"
	build/plugin/Release/prueba_plugin.exe $VST $SYX > $SALIDA/plugin.txt 2>&1	# sola: mide rendimiento
	ver plugin $?; soltar; grep "tarde" $SALIDA/plugin.txt
	sha256sum $VST/Contents/x86_64-win/GB-1.vst3 ;;
comparar)
	compilar plugin GB1_VST3 comparar_performances
	C=${3:-build/performances-gary/GB-1 Performances}
	build/plugin/Release/comparar_performances.exe "$2" $VST "$C" "$C" || mal=1
	echo "Ojo: sólo prueba lo que esas performances usan." ;;
estres)
	compilar plugin prueba_estres
	C=${2:-build/performances-gary/GB-1 Performances}
	for s in 1 2; do build/plugin/Release/prueba_estres.exe $SYX "$C" 60 $s > $SALIDA/estres$s.txt 2>&1 & p[$s]=$!; done
	for s in 1 2; do wait ${p[$s]}; ver estres$s $?; grep -E "acciones" $SALIDA/estres$s.txt; done ;;
*) sed -n 2,8p "$0"; exit 2 ;;
esac
exit $mal
