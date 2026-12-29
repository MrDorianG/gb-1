# Fase 4: pestaña Edit y My voices

20 de diciembre de 2026. Instalada y probada en FL. Ahí apareció una falla al automatizar, ya corregida.

## Cambios en Main, pedidos por Gary

- Botones A y B en la biblioteca: cambian de lado sin salir, con el mismo cartucho y la misma búsqueda.
- La ruedita sobre la bolita A o B cambia el volumen de ese lado.
- `Presets` y sus flechas, más chico y centrado en el cuadrado de cada lado.
- La tecla apretada se oscurece, sin los colores de A y B. La franja de arriba sigue mostrando qué lado toca cada zona.

## Qué hay de nuevo

- **Edit:** seis operadores arriba, el elegido completo en el medio y lo común abajo. Se abre en el último lado tocado.
- Las envolventes se editan con los puntos o con los sliders.
- **Copy to A / B:** copia la voz completa. No toca volumen, paneo, desafinar ni octava.
- **Save voice:** guarda en `%APPDATA%\Garyware\GB-1 Voices`. Si ya existe una con ese nombre, el botón dice `Replace`.
- **Automatización:** 302 parámetros nuevos, después de los 12 que había.
- El guardado pasa a la versión 3. Abre los de las fases 2 y 3.

## Comprobado

| Qué | Resultado |
|---|---|
| Motor | `ctest`, 4 de 4, incluida la comparación con Dexed |
| `prueba_ventana` | 90 comprobaciones, sin fallas |
| `prueba_plugin` | sin fallas |
| Cada control de Edit | cambia sólo su valor, en su operador y su lado, y se deshace |
| Nota sonando | sigue mientras se edita |
| Deshacer | no pisa lo que movió la automatización |
| 8 copias a la vez | ningún bloque tarde; peor bloque 0,46 ms de 5,33 |
| 4 copias con la voz automatizada en cada bloque | ninguno tarde; peor 0,27 ms |
| Dibujar Edit entera | 10 ms |

## Para saber

- La envolvente de tono editada se oye desde la nota siguiente, como en Dexed.
- El dibujo de las envolventes es orientativo: los tiempos no están a escala.
- Algunos cartuchos traen niveles mayores que 99. Suenan como en Dexed y el control muestra 99 hasta que se lo mueve.
- Las voces guardadas y las performances todavía no se pueden borrar ni renombrar desde el plugin.

## Probado en FL Studio 20

Con la primera versión instalada (SHA-256 `f9d0325c…bc76`):

- Abre un proyecto de la fase 3 con sus voces y su mezcla.
- Andan los cuatro cambios de Main, editar con el patrón sonando, deshacer, copiar a B, guardar una voz y ponerla en el otro lado.
- FL muestra el nombre y el valor de cada control, y crea clips de automatización.
- Guardar, cerrar, sacar la voz de `GB-1 Voices` y reabrir: vuelve todo, y el WAV exportado es idéntico.

## La falla que apareció

En el WAV, el lado A sonaba mucho más bajo de lo esperado. Con cualquier cambio de la voz, Dexed manda las envolventes de la nota que suena directo al tercer tramo. Moviendo una perilla casi no se nota. Con un clip moviendo un control todo el tiempo, las notas se quedaban sin ataque, y mover Level con la nota sonando no daba el volumen correcto.

Corregido en `motor/dexed/msfa/env.*`: la envolvente sigue por donde iba y sólo cambia si cambió algo suyo. Level se oye enseguida, y puede pasar por cero sin apagar la nota. Sin editar suena idéntico a Dexed. Hay pruebas nuevas en `prueba_motor`, `editar()`; siete fallaban antes del cambio.

La versión corregida (SHA-256 `8a7dedcc…15e9`) está instalada. El mismo proyecto, exportado desde FL con Feedback automatizado:

| | Diferencia entre B y A |
|---|---|
| Con la falla | 28 dB, y A sin ataque |
| Corregida | 5,2 dB, con el ataque completo |
| Lo que da el motor sin automatizar nada | 5,0 dB |

El lado B, sin automatización, quedó idéntico muestra por muestra.

## Sin probar

- Otros DAW.

## Para ver más adelante (resuelto en la fase 5)

- Al cerrar y abrir la ventana, o al exportar, el panel vuelve a Main.
