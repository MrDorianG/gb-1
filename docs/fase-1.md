# Fase 1: el motor

Dos DX7 tocando a la vez, sin ventana. 19 de diciembre de 2026.

## Verificado

- **Suena igual que Dexed.** Los 33 bancos que trae Dexed (1056 presets), con acordes, pedal, rueda, bend y 24 notas seguidas, a 44,1 y 96 kHz: ni una muestra distinta. Se compara cada lado con el código original de Dexed 1.1.1, no con el plugin compilado.
- **Los lados no se mezclan.** A y B juntos dan exactamente lo mismo que por separado.
- **El bloque del DAW no cambia el sonido.** De 1 a 8192 muestras, idéntico.
- **Afinación:** error menor a 0,04 cents de 44,1 a 192 kHz.
- **Paneo:** el volumen no cambia al moverlo, y a fondo el otro canal queda en cero.
- **Sin notas pegadas** al cambiar de Dual a Split con el pedal, ni al cambiar la octava con una tecla apretada.

## Nivel

Pico de un lado con un acorde de cuatro notas, en 96 presets: lo común es 0,7 y el más fuerte llega a 1,7. La salida general quedó en 0,7, para que los dos más fuertes juntos no saturen con el volumen inicial de 80 %. Con el volumen al máximo o más notas, puede saturar.

**Cambió después de la fase 5:** Gary pidió sacar ese 0,7. Ver `fase-5.md`.

## Carga

32 voces, sin ventana, en el i5-1155G7 enchufado y con el navegador abierto. Tres corridas, en porcentaje de un núcleo:

| Frecuencia | Medio | Peor preset |
|---|---|---|
| 44,1 kHz | 3,2 a 3,8 | 4,5 |
| 48 kHz | 3,9 a 4,3 | 5,1 |
| 96 kHz | 7,6 a 8,0 | 10,1 |

## Decisiones

- El bend mueve 2 semitonos y la rueda agrega vibrato hasta la mitad. En los presets con Pitch Sens en 0, la rueda no hace nada.
- Los eventos entran cada 64 muestras, como en Dexed: hasta 1,5 ms después a 44,1 kHz.
- Las notas que se salen del rango del motor suenan en la octava más cercana.

## Sin comprobar

- El detector de accesos indebidos a memoria: el de este Visual Studio no arranca en esta versión de Windows. En su lugar se probaron 640 voces con datos al azar, sin errores.

## Escuchar

`salida/`, con OB Genviv\ a la izquierda y Slow3D Pad a la derecha. Se rehacen así:

```bash
build/motor/Release/gb1_consola.exe build/motor/bancos/Dexed_01.syx 8 31 salida
```
