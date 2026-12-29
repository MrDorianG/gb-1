# Fase 2: plugin mínimo

VST3 y programa suelto, con una ventana básica. 19 de diciembre de 2026. **En FL Studio abre, suena, carga cartuchos y responden las perillas (probado por Gary). Guardar, reabrir y exportar se confirmaron con la versión de la fase 3.**

## Qué hace

- Por lado: abrir un cartucho `.syx`, elegir preset, volumen y paneo.
- El DAW puede automatizar eso (menos el preset) y también On, Detune, Octave, Mode y Split Point, que todavía no están en la ventana.
- El proyecto guarda los cartuchos adentro: si el `.syx` se mueve o se borra, suena igual.
- Una ventana nueva arranca con el último cartucho que se abrió. Esa ruta se anota en `%APPDATA%\Garyware`.

## Verificado

Con un programa que carga el VST3 como lo haría un DAW, y otro que prueba la ventana:

- Afinación de 44,1 a 192 kHz, con error menor a 0,04 cents. La primera nota sale en menos de 1 ms.
- Bloques de 1 a 8192: sonido idéntico, también con rueda, bend y pedal.
- Guardar y reabrir: mismo estado y mismo sonido, sin el `.syx`.
- Guardado cortado en cualquier punto: queda lo que había. 3000 guardados con datos cambiados: sigue andando.
- Dos GB-1 a distinta frecuencia no se desafinan entre sí. En Dexed las tablas son comunes; acá son de cada hilo.
- 3000 eventos en un bloque no dejan notas pegadas.
- Abrir y cerrar 20 veces.

## Tiempo real

Hasta 16 notas por lado, 48 kHz, bloques de 256 (5,33 ms), enchufado. Cinco vueltas con 1, 2, 4 y 8 copias a la vez: ningún bloque tarde, y el peor tardó 0,5 ms.

En una vuelta anterior, sin prioridad de audio, hubo hasta 35 bloques tarde de 7496. Con la prioridad que usa un DAW no se repitió.

## Demora al abrir un cartucho

Gary notó en FL cerca de un segundo sin sonido después de elegir el archivo. Medido fuera de FL, desde que se acepta:

| Parte | Tiempo |
|---|---|
| Windows cierra su ventana y devuelve el archivo | 83 a 108 ms |
| El plugin lee el cartucho y lo anota | 1 a 14 ms |
| El sonido cambia | en el bloque siguiente |

Mientras tanto sigue activo el preset anterior, así que el silencio no sale de la carga. Puede ser que las notas no lleguen hasta que Windows le devuelve el control a FL (supuesto, no medido en FL). En la fase 3 apareció una causa probable: ver `fase-3.md`.

Para la fase 3: la biblioteca muestra los cartuchos de la carpeta del último que se abrió, y cambiar entre ellos no pasa por la ventana de Windows.

## Sin comprobar

Nada pendiente: lo que faltaba se probó en la fase 3.
