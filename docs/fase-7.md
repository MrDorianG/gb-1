# Fase 7: salida y modulación

✅ Las cuatro partes programadas y probadas el 21 de diciembre de 2026. Las cuatro están instaladas en FL. Gary aprobó la fase el 22 de diciembre.

## Qué hay

| Parte | Qué |
|---|---|
| 1. Salida | Perilla Out, de -inf a +6 dB, y vúmetros L y R. Al final de todo; no es modulable. |
| 2. Motor | Ruedas de Pitch y Mod en Main. 4 macros, 4 LFO, 2 envolventes, 2 RND, Random, Velocity, Keyboard y Mod wheel. Hasta 64 conexiones. |
| 3. Placa | Abajo en todas las pestañas: macros con nombre, dibujos en movimiento, forma en grande y arrastrar para asignar. |
| 4. Matrix | Una pestaña con todas las modulaciones, una por renglón. |

### Matrix

- Fuente y destino se eligen de una lista. Lo repetido y lo que no se acepta sale apagado.
- Cantidad, Bipolar, Mute y Remove por renglón; «+ New modulation» al final y «Clear all» arriba. Todo se deshace.
- Mute oscurece el renglón, sin luz.
- Soltar una fuente de la placa sobre la lista crea su renglón y abre los destinos.
- Escape, otro clic en el mismo lugar o un clic afuera cierran la lista.

Distinto de la maqueta: la cantidad va al lado de la perilla, no abajo. Así entran nueve renglones a la vista.

### Tempo sync

En Chorus, Phaser, Tremolo y Delay, la conexión a Rate o Time mueve la división cuando Sync está prendido, a saltos.

## Dónde está

| Archivo | Qué |
|---|---|
| `motor/src/modulacion.*` | Fuentes y conexiones |
| `plugin/src/modulador.*` | Parámetros, nombres, formas y guardado |
| `plugin/src/asignar.*` | Arrastrar, arcos y bolita ámbar |
| `plugin/src/placamod.*` | La placa y la forma en grande |
| `plugin/src/matriz.*` | Matrix |

El guardado va en la versión 5 y se siguen leyendo de la 1 a la 4. Eran 411 parámetros. Lo que cambió después está en `pendientes.md`.

## Pruebas y medidas

| Qué | Resultado |
|---|---|
| `ctest` | 6 de 6. Sin modulación, idéntico a Dexed |
| `prueba_ventana` y `prueba_plugin` | Sin fallas |
| Destinos | Los 345 probados se mueven, con los nueve efectos |
| 32 notas, cuatro efectos y 16 conexiones | 7,0 % de un núcleo; 5,7 % sin conexiones |
| Ventana abierta, 16 modulaciones | Suma entre 6 y 7,5 % de un núcleo (medido antes de Matrix) |
| 1 a 8 plugins a la vez | Ningún bloque tarde |

## Fallas encontradas

- **Doble clic** (la vio Gary): JUCE lo avisa después de soltar el botón, y la prueba lo imitaba antes. Fallaba en la bolita ámbar, en los puntos de las formas y en A y B de la pantalla de paneo. Corregidos la prueba y los tres.

## Sin probar

- La tecla Escape: se probó la cancelación, no la tecla.
