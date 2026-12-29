# Modulación: prueba de viabilidad

21 de diciembre de 2026. Hecha sobre una copia del motor; el motor de GB-1 no se tocó. Fuentes y audios en `salida/prueba-modulacion/`.

**Resultado: viable.** Ya está en el plugin: lo hecho y las medidas, en `fase-7.md`.

## Cómo se movería cada cosa

Hoy un control se mueve de a un valor entero. Para modular hay que entrar más abajo, en la escala interna del motor:

| Qué | Cómo | Estado |
|---|---|---|
| Nivel de operador | Se resta en la escala interna de la envolvente, por nota y cada 64 muestras | ✅ probado |
| Afinación de operador | Se suma a la altura interna, por nota | ✅ probado |
| Feedback | Ganancia continua en vez de 8 posiciones, por lado | ✅ probado |
| Envolvente o LFO propio de cada nota | Lo permite el mismo camino | ✅ probado con una envolvente |
| Pan, volumen, efectos | El motor ya los suaviza al mover la perilla | 🟡 sin probar con un LFO |
| R y L de las envolventes, curvas de teclado | De a enteros, con `editarVoz` | 🟡 sin probar |

## Medidas

- Ruido agregado, un seno con el volumen movido por un LFO de 6 Hz: sin mover −78,8 dB; con la rampa exacta −77,7 dB. Sin ella, −71,3 dB: el motor redondea las rampas muy chicas.
- Mayor salto de brillo cada 20 ms, un modulador y una portadora: de a enteros 2,7 dB; fino 1,3 dB.
- Lo mismo con el feedback: de a enteros 23,5 dB; fino 12,7 dB.
- Consumo de un lado con 16 notas, los seis operadores movidos en nivel y tono: de 2,76 a 3,01 % de un núcleo. No incluye calcular las curvas de los LFO.

## Para tener en cuenta al programarlo

- Sin nada asignado tiene que seguir dando lo mismo que Dexed, muestra por muestra: la rampa exacta y el feedback continuo se usan sólo al modular.
- El nivel se baja desde el máximo al que llega la modulación. Si se sumara desde abajo, una nota soltada podría no apagarse nunca.

## Decisiones

- **Feedback** (Gary, 21 de diciembre): la perilla queda como la original, de 0 a 7, para seguir siendo compatible con Dexed y los .syx. Modularlo no cambia ese valor guardado, así que se puede asignar igual que el resto.
- **Notas y envolventes** (21 de diciembre): lo que mueve la voz del DX7 tiene una envolvente por nota. Volumen, paneo y efectos son compartidos: ahí manda la última nota tocada.
- **Fuentes:** 4 macros, 4 LFO, 2 envolventes, 2 randoms (RND), Random, Velocity, Keyboard y Mod wheel. Desde el 23 de diciembre, las perillas de la modulación y los macros aceptan cualquier fuente; antes, sólo macros, Random, Velocity, Keyboard y Mod wheel.
- **Random, Velocity y Keyboard:** un valor por nota. Random saca uno nuevo con cada nota y lo mantiene; Keyboard sigue la altura, con el medio en C5. Desde el 23 de diciembre toda modulación nueva va para un solo lado, y con Shift apretado al soltarla entra en Bipolar.
- **Ruedas** (Gary, 21 de diciembre): Pitch bend y Mod wheel al costado del teclado, sólo en Main. No se guardan. Mod wheel es fuente en Matrix.
- **Tempo sync** (Gary, 21 de diciembre): en Chorus, Phaser, Tremolo y Delay, la conexión a Rate o Time mueve la división cuando Sync está prendido, a saltos. Es la misma conexión que la de la perilla. En Rate, más es más rápido; en Time, más es más largo. Los LFO y RND con Sync no se modulan.
- **Envolventes:** Delay, Attack, Decay, Sustain y Release. Sin Hold. Las curvas de Attack, Decay y Release se doblan en el dibujo grande.
- **Matrix:** pestaña entre Edit y Effects. Fuente y destino se eligen de una lista; cada fila tiene Mute.
- **Salida:** perilla Out, de -inf a +6 dB (la maqueta dice -24), al final de todo, y vúmetros izquierdo y derecho. No es modulable. Se guarda en el proyecto; abrir una performance no la mueve.
