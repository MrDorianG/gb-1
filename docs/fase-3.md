# Fase 3: pestaña Main

La pestaña Main de la maqueta, funcionando. 20 de diciembre de 2026. **Probada en FL Studio 20.**

## Qué hace

- **Biblioteca:** al abrir un `.syx` aparecen todos los de su carpeta, hasta 500. Cambiar de cartucho ya no usa la ventana de Windows. Busca por nombre en todos.
- **Flechas de preset:** al terminar un cartucho siguen con el de al lado.
- **Performances:** las dos voces, la mezcla, el modo y el corte. Un archivo `.gb1` cada una en `%APPDATA%\Garyware\GB-1 Performances`. Si el nombre ya existe, el botón dice `Replace`.
- **Deshacer:** 100 pasos, uno por gesto, con los botones. Sin atajos de teclado, para no chocar con los de cada DAW. No toca lo que movió la automatización. Si el DAW abre otro proyecto, se vacía.
- **Teclado:** suena con el mouse y muestra lo que llega del DAW, con el color del lado que toca. En Split, el corte se arrastra desde la franja de arriba.
- **Cambiar de preset tocando:** la nota que suena termina con el preset anterior. El LFO es uno por lado, así que el vibrato de esa nota pasa a ser el del nuevo.
- **Tamaño:** se agranda desde la esquina, de 0,6 a 2 veces, y lo recuerda.

## Cambios respecto de la fase 2

- A y B arrancan al centro. Detune va hasta 50 c y Octave hasta 2, como dice el diseño.
- El guardado pasó a la versión 2, que suma el nombre de la performance. La versión 1 se sigue leyendo.

## Diferencias con la maqueta

- Un clic en una tecla la toca. En la maqueta movía el corte.
- En la maqueta, al arrastrar el corte no se podía elegir una blanca con una negra a su izquierda. Corregido.
- Save pide el nombre.
- `My voices` y Edit llegan en la fase 4.

## Verificado

- Motor: las 4 pruebas, y los 33 bancos (1056 presets) idénticos al código de Dexed.
- Ventana: 56 comprobaciones con mouse simulado: quién tiene el teclado de la PC, perillas, paneo, corte en las 71 notas posibles, biblioteca, performances, deshacer, proyectos de la fase 2 y guardados rotos.
- VST3: afinación, bloques de 1 a 8192, guardar y reabrir, notas pegadas, abrir y cerrar 20 veces.
- El programa suelto abre, responde y cierra.
- FL Studio 20: abrir, buscar, elegir presets, deshacer y rehacer, abrir un `.syx`, guardar, cerrar, reabrir y exportar. El WAV exportado antes de cerrar y el de después de reabrir son idénticos.

| Medición, i5-1155G7 enchufado | Resultado |
|---|---|
| Abrir un cartucho y leer los 33 de la carpeta | 15 a 31 ms |
| Leer una carpeta de 600 | 364 a 743 ms, sin trabar la ventana |
| Redibujar una perilla / todo el panel, a tamaño normal | cerca de 1 ms / 12 a 17 ms |
| Audio, de 1 a 8 copias, cuatro vueltas | ningún bloque tarde; el peor, 0,6 de 5,3 ms |

## El teclado de la PC dejaba de tocar

Encontrado al probar en FL. Después de escribir en la búsqueda, Windows le seguía mandando las teclas a la ventana del GB-1 y las notas no llegaban a FL hasta hacer clic en el título.

- `plugin/src/foco.cpp` recuerda qué ventana del DAW tenía el teclado y se lo devuelve al cerrar, al elegir un archivo o con un clic fuera del campo de texto.
- Dárselo a la ventana madre del plugin no alcanza: en FL las notas no suenan.
- Es probable que explique el silencio al abrir un cartucho que Gary notó en la fase 2 (supuesto: no se midió con aquella versión). Con ésta, la nota tocada un segundo después de abrirlo suena.

## Sin comprobar

- Otros DAW.
- Abrir en FL un proyecto guardado con la fase 2: no hay ninguno. Fuera de FL, ese guardado se lee bien.
- Las performances guardadas desde FL: ahí sólo se abrió y canceló el nombre.
