# Fase 5: primera versión

20 de diciembre de 2026. Instalada y probada en FL Studio 20. Versión 1.0.0, **sin publicar**.

## Cambios pedidos por Gary

- **Sección vacía** en todas las pantallas, para los efectos. En Main y en la biblioteca está sobre el teclado; en Edit, abajo de todo.
- **Main:** los lados y la pantalla del medio son más bajos. Las bolitas A y B crecen más con el volumen: 54 de diámetro al 100 %, antes 34.
- **Edit:** más compacta, sin achicar la letra de los controles.
- **LFO:** más Speed, más vueltas en el dibujo. Con Delay la onda tarda en aparecer. Crece con Pitch Mod o Amp Mod, el que sea mayor. Es orientativo.
- **Algoritmo:** un clic en un operador lo apaga o lo enciende, y lo muestra abajo. Para elegir sin apagar están las tarjetas.

También, anotado en la fase 4: al cerrar y abrir la ventana sigue en la misma pestaña y el mismo lado. No se guarda en el proyecto.

## Comprobado

| Qué | Resultado |
|---|---|
| Motor | `ctest`, 4 de 4, incluida la comparación con Dexed |
| `prueba_ventana` | 100 comprobaciones, sin fallas |
| `prueba_plugin` | 36, sin fallas |
| Clics en los botones | 330 puntos en cada tamaño: chico, normal y doble |
| Controles desde el DAW | los 314 llegan y vuelven al reabrir |
| 8 copias a la vez | ningún bloque tarde; peor 0,45 ms de 5,33 |

## Sesión en FL

- Instalada con permiso. SHA-256 `7f877e17…502b`, igual al compilado. La anterior quedó en `build/instalado-fase-4b`.
- Los proyectos de las fases 3 y 4 abren y exportan un WAV idéntico, byte por byte, al de antes.
- Con el mouse y el proyecto sonando: bolitas, Speed, clic en dos operadores, deshacer, biblioteca y guardar una performance.
- Al cerrar y abrir la ventana del plugin siguió en Edit.
- Guardado, cerrado y reabierto: volvieron volúmenes, operadores apagados, LFO y nombre. Dos exportaciones seguidas, idénticas.

El algoritmo chico de Main no distingue los operadores apagados; el de Edit sí.

## Revisión para publicar

- Los compilados no tienen nombres, rutas ni cartuchos adentro.
- El diseño (`docs/diseno/index.html` y `datos.js`) lleva tres bancos de Dexed para la maqueta. Quedan fuera del repositorio.
- Agregado: README, licencia Apache 2.0 de la parte de Google y un aviso en cada archivo cambiado de Dexed.
- El plugin no trae presets: el README dice qué conseguir.

## Ajuste posterior, instalado

- La sección vacía pasó de 98 a 128 de alto en Main y en Edit, y es para la modulación. En Main bajaron las pantallas de A, B y el paneo; en Edit, las dos filas por igual, a 190.
- En los menús de presets y de performances ya no está: la lista ocupa ese lugar, con botones más altos.
- Pasan `prueba_ventana` y `prueba_plugin`. Instalada con permiso, SHA-256 `75950d03…`; la anterior quedó en `build/instalado-fase-5a`. Falta que Gary la pruebe en FL.
- Gary decidió no publicar hasta terminar las fases 6 y 7.

## Volumen y feedback, instalado

**Volumen.** Gary pidió sacar la reducción fija de 0,7 de la salida. Ahora, con Volume al 100 % y el paneo a fondo, sale exactamente lo que da el motor de Dexed. Todo suena 3 dB más fuerte, también los proyectos guardados. Volume actúa después de la síntesis; hay una prueba nueva que lo comprueba. Puede pasar de 0 dB: se baja con Volume.

**Feedback.** Gary notó que, con Feedback y Level al máximo, el operador no llega a ruido. No era por el volumen. Dexed divide el feedback por cuatro en los algoritmos 4, 6 y 32. GB-1 hacía lo mismo; con el sí de Gary, ya no. En los otros 29 no cambió nada.

Operador 6 solo, en el algoritmo 32. 1 es una nota que se repite igual; cerca de 0, ruido:

| Feedback 7 | La 2 | La 3 | La 4 |
|---|---|---|---|
| Como Dexed | 1,00 | 1,00 | 1,00 |
| GB-1 ahora | 0,47 | 0,40 | 0,23 |

Los presets de esos tres algoritmos que usan feedback suenan más ásperos que en Dexed. Para igualarlo, bajar Feedback en 2: 7 allá es 5 acá. No sabemos cuál se parece más a un DX7 real. La comparación con Dexed usa esa equivalencia y sigue dando idéntico.

Instalada con permiso, SHA-256 `bb358762…dd3a`; la anterior quedó en `build/instalado-fase-5b`. Pasan `ctest`, `prueba_ventana` y `prueba_plugin`. En FL, los proyectos de las fases 3 y 4 exportan el mismo sonido, 3 dB más fuerte. Ninguno usa esos tres algoritmos.

**Cerrada el 20 de diciembre de 2026.** Gary la probó: el volumen y el feedback quedaron como quería.

## Falta

- Crear el repositorio, revisar el historial y armar el ZIP, después de las fases 6 y 7.
- Otros DAW: sin probar.

Voces y performances todavía no se pueden borrar ni renombrar desde el plugin.
