# Fase 6: efectos

## Primera parte: los cuatro módulos, con Chorus, Delay y Reverb

✅ Hecho y probado, sin instalar todavía.

### Qué hay

- **Pestaña Effects**, al lado de Main y Edit: cuatro módulos en fila, en el orden en que pasa el sonido. Cada uno elige su efecto con la lista o con las flechas, se prende y se apaga, y va en A, en A + B o en B. Las medidas son las de la maqueta aprobada.
- **Chorus** (Rate, Mix, Depth, Width, Tone), **Delay** (Time, Mix, Feedback, Ping Pong, Tone) y **Reverb** (Decay, Mix, Size, Pre-delay, Damp). Chorus y Delay pueden seguir el tempo del proyecto: la primera perilla pasa a elegir la división (1/16 a 1/2.).
- Los otros seis efectos están en la lista de parámetros desde ahora, para que la automatización no cambie de lugar cuando lleguen. La ventana todavía no los muestra.
- **40 controles nuevos** (`fx1_tipo`, `fx1_on`, `fx1_de`, `fx1_sync`, `fx1_div`, `fx1_p1`…`fx1_p5`, y lo mismo del 2 al 4). Van en el guardado, las performances y deshacer. Elegir un efecto pone sus perillas como vienen, en un solo paso para deshacer.
- El guardado sigue en la versión 3: un proyecto anterior abre con los cuatro módulos vacíos y suena igual que antes.
- El plugin le avisa al DAW cuánto dura la cola de los efectos, para que el exportado no la corte.

### Cómo está hecho

- Todo en el motor, sin JUCE: `motor/src/cadena.h` y `cadena.cpp`. Trabaja de a 64 muestras; los movimientos y las ondas se calculan una vez por módulo y los comparten A y B.
- Chorus adaptado del Ensemble de Rings y Reverb adaptada de la de Clouds (Emilie Gillet, MIT). Delay propio. La Reverb mantiene su duración a cualquier frecuencia de muestreo.
- **A + B:** desde el último módulo que necesita los lados separados, la mezcla pasa una sola vez por cada efecto. No se escucha la diferencia (medido: -135 dB) y ahorra trabajo.
- Prender, apagar, cambiar de lado o de efecto funde en 10 ms. Size se desliza.
- **Delay como cinta** (pedido de Gary después de escucharlo): al mover Time mientras suena, la lectura se desliza y las repeticiones suben o bajan de tono, como el modo «tape» del delay de Surge (sst-effects, GPL v3; la idea, no su código). Llega en unos 120 ms, con inercia para que el tono no salte, y como mucho al 80 % de la velocidad normal: el tono va de 0,2 a 1,8 veces y nunca se da vuelta. Pasa lo mismo al cambiar la división o el tempo con Tempo sync. Un módulo que queda en silencio se duerme y no gasta.

### Pruebas

`motor/pruebas/prueba_efectos.cpp` (en `ctest`), todo bien:

| Qué | Resultado |
|---|---|
| Sin efectos, o con los cuatro apagados | Sale exactamente A + B |
| Juntar A y B o no | Diferencia de -135 dB |
| Un efecto sólo en B | A sale intacto |
| Ecos del Delay | Caen a tiempo a 44,1, 48, 96 y 192 kHz; Ping Pong empieza a la izquierda |
| Time como cinta | 1000 Hz suben a 1694 al acortar Time y bajan a 306 al alargarlo; quieto, vuelve a 1000 |
| Tempo sync | Las ocho divisiones, de 20 a 300 BPM, también en 3/4 |
| Duración de la Reverb | Pide 0,3 / 0,8 / 1,6 / 4,8 / 12 s y mide 0,28 / 0,87 / 1,79 / 4,57 / 11,2 s, igual en las cuatro frecuencias |
| Volumen con Mix 0 | Igual al sonido sin efecto |
| Clics | Mover cualquier perilla de punta a punta 8 veces por segundo, prender, cambiar de lado y de efecto: todo 42 dB o más por debajo de un corte |
| Silencio | Termina en silencio exacto, y los ecos viejos no reaparecen |
| Cualquier combinación al azar | No se escapa; un tempo imposible no lo rompe |
| Costo | Chorus 1 %, Delay 0,6 %, Reverb 0,8 % de un núcleo; cuatro Reverb en A + B, 2 % |

Encontradas y corregidas en el camino: Size se movía a saltos; al prender o apagar un módulo el volumen bajaba un momento; la Reverb con Decay corto sonaba más larga de lo pedido.

En el plugin, `prueba_ventana` (pestaña Effects: lista, flechas, lados, sync, On, nada se pisa, clics a tres tamaños, guardar y reabrir, proyecto anterior, la reverb se oye) y `prueba_plugin` (los 354 controles llegan desde el DAW y vuelven al reabrir; hasta 8 a la vez en tiempo real): todo bien. La comparación con Dexed sigue idéntica.

Fotos: `build/fotos/effects*.png`.

## Segunda parte: Phaser, Tremolo, EQ y Crush

✅ Hechos y probados, sin instalar todavía.

- **Phaser** (Rate, Mix, Depth, Feedback, Center): seis pasos que corren la fase, como el de JUCE, escritos en el motor. Feedback llega hasta 0,85 y baja un poco la entrada, para que no se dispare el volumen. La pantalla dibuja la respuesta real y se mueve con la onda que suena (el motor le pasa a la ventana en qué punto va).
- **Tremolo** (Rate, Depth, Shape, Stereo, Mix): Shape mezcla Sine, Tri, Saw, Sqr y Pulse. La ganancia se suaviza 1,5 ms para que la cuadrada no haga clic. Stereo adelanta la izquierda hasta media vuelta.
- **EQ** (Low ±15 dB en 150 Hz, High ±15 dB en 5 kHz, Mid ±15 dB de 200 Hz a 6 kHz, Level ±12 dB): filtros de estados variables de Andy Simper, que aguantan que los muevan rápido sin golpes (con los biquad comunes, mover High de golpe hacía un clic chico).
- **Crush** (Bits 4 a 16, Mix, Rate 1 a 48 kHz, Level ±12 dB). Como distorsiona, A y B pasan siempre por separado.
- Las perillas que tienen el cero en el medio (las de dB) llenan la escala desde ahí.
- El recorrido del Phaser y las ganancias del EQ se suavizan en 30 ms; lo demás, en 5 ms.

| Prueba | Resultado |
|---|---|
| Phaser quieto, Mix a la mitad | Hueco de -76 dB justo en Center; a 2,5 kHz, -3,9 dB; con Mix 0 no toca nada |
| Tremolo | Va de todo a nada con Depth al máximo; mide la velocidad de Rate; con Stereo los lados van al revés |
| EQ | Plano: 0,00 dB. Low +15 en 40 Hz: 14,9; High +15 en 15 kHz: 14,9; Mid -15: -15,0; Level +12: 12,0 |
| Crush | 16 bits: error de 0,000009; 4 bits: 0,036; a 1 kHz toma una muestra de cada 48 |
| Juntar A y B con los siete efectos mezclados | -138 dB de diferencia |
| Clics, silencio exacto, combinaciones al azar | Todo bien en los siete (Crush no entra en la de clics: su sonido es justamente escalonado) |

## Tercera parte: Drive y Filter, con Surge

✅ Hechos y probados, sin instalar todavía.

- Bibliotecas de Surge, GPL v3, en `terceros/` sin cambios: sst-waveshapers (`dd12f31a`), sst-filters (`4d4aa89d`) y sst-basic-blocks (`304e9540`). En una PC con procesador Intel o AMD usan sus propias instrucciones: no hace falta SIMDe (`SIMDE_UNAVAILABLE`).
- Todo lo de Surge pasa por `motor/src/surge.*`, así sus encabezados no se mezclan con el resto del motor.
- **Drive** (Drive hasta +24 dB, Mix, Type, Tone 500 Hz a 18 kHz, Level ±12 dB): doce formas de Surge. Por dentro trabaja al doble de frecuencia, con el sobremuestreo de sst-filters. Después, un filtro en 10 Hz saca el corrimiento fijo que dejan algunas formas. Asymmetric, tal como viene de Surge, crece sin techo del lado negativo (con Drive al máximo llegaba a 12 veces la entrada): acá se frena en ±3 antes de la forma.
- **Filter** (Cutoff 20 Hz a 20 kHz, Resonance, Type, Mix, Level ±12 dB): doce filtros de Surge. Los coeficientes se calculan una vez por tramo de 64 muestras; A y B los comparten, y se deslizan solos dentro del tramo. Cutoff y Resonance se suavizan en 30 ms.
- Type no es una perilla: en la fila de Tempo sync aparecen ◀ nombre ▶, y el nombre abre la lista de los doce en el lugar del dibujo. Cambiar de tipo pasa por el fundido de 10 ms, como cambiar de efecto.
- Los dibujos salen del código que suena: la curva del Drive pasa una rampa por la forma elegida, y la del Filter mide la respuesta del filtro a un golpe. Con Resonance alta los filtros de Surge silban solos; la medición se apaga en unos 12 ms para que ese silbido quede como un pico y no tape la curva.

| Prueba | Resultado |
|---|---|
| Filter en 1 kHz | LP 12 deja 100 Hz a -0,1 dB y baja 8 kHz a -35,8; HP 24 baja 100 Hz a -80,1 y deja 8 kHz a -0,3 |
| Resonance al máximo | Los doce tipos, en 0, 50 y 100 de Cutoff, de 44,1 a 192 kHz: el pico más alto, 1,7 |
| Drive | Mix 0 no toca nada; Level +12 suma 12,0 dB; las doce formas suenan sin irse de nivel |
| Lo que rebota en Drive | En el peor caso (Hard al máximo con 15 kHz) queda a -18 dB, por encima de 12 kHz casi todo. Es lo que da el doble de frecuencia, como en Surge |
| Clics | Mover Cutoff, Resonance, Type, Mix y Level de golpe, todo bien. Resonance se prueba hasta 75: más arriba el filtro silba solo, y ese silbido se mediría como clic aunque nadie la mueva |
| Juntar A y B con un Drive delante | -114 dB de diferencia |
| Costo | Drive 1,5 %, Filter 0,8 % de un núcleo; Drive, Filter, Drive, Filter, 3,2 % |

En el plugin, `prueba_ventana` suma: Type entre flechas y sin su perilla, las flechas dan la vuelta, la lista de doce se abre de a una y se deshace en un paso. `prueba_plugin`: todo bien, 8 a la vez sin bloques tarde. `ctest`, con la comparación con Dexed: 5 de 5. Fotos: `build/fotos/effects-3*.png`.

## Correcciones después de escucharlo en FL

Gary: «me gusta». Lo que pidió cambiar:

- **Level del Drive**, de +6 a -24 dB (la distorsión ya sube mucho el volumen). El cero queda en 80 % de la perilla, y la escala se llena desde ahí. Level ajusta sólo lo distorsionado: con Mix al 100 % es la salida del módulo. Los otros Level siguen en ±12 dB.
- **Mix del Phaser:** no era un error del dibujo. Los huecos son más hondos cuando lo seco y lo corrido llegan parejos; antes eso pasaba cerca del 60 % y al 100 % el efecto bajaba. Ahora el 100 % es el máximo: lo seco baja lo justo para borrar del todo la frecuencia que da vuelta, también con Feedback. Mix viene en 100 %, que suena como antes venía en 50 %. Con ruido pierde 3 dB al máximo: es lo que se lleva el hueco.
- **Dibujo del Tremolo:** R estaba dibujado en espejo. Ahora L y R van para el mismo lado: con Stereo en 0 coinciden.
- **Lugar para la modulación:** los módulos de Effects bajan de 669 a 529 de alto (dibujo de 86, perillas de 90 y 60) y abajo queda la placa vacía, en el mismo lugar que en Edit.

Pruebas: `ctest` 5 de 5 con la comparación con Dexed; `prueba_efectos`, `prueba_ventana` y `prueba_plugin`, todo bien.

### Falta

- ✅ Instalado en FL (primera versión, `e727c7b8…6cfb`; la anterior en `build/instalado-fase-5c`). Gary: «delay, buen sonido».
- ✅ Instalado en FL el 20 de diciembre: los nueve efectos y el delay como cinta (`f3e14f6f…3d19`; la anterior en `build/instalado-fase-6a`). Gary: «me gusta».
- ✅ Correcciones instaladas en FL (`dc43ced2…5175`; la anterior en `build/instalado-fase-6b`).
- La maqueta del diseño todavía tiene los módulos de Effects altos, sin la placa de modulación.

## Ajustes del 21 de diciembre

Pedidos por Gary mientras arma sus presets:

- **Octave** de -3 a +3 en cada lado.
- **Tone del Drive** desde 300 Hz (antes 500) y **Rate del Crush** desde 30 Hz (antes 1 kHz). Los dos arrancan en los mismos Hz que antes. Los otros Tone no cambian.
- **Time del Delay** de 10 a 2000 ms, antes 1000. Iba de a 10 ms porque todas las perillas se mueven de a 1 %. Ahora va de a 1 ms: con la rueda, o arrastrando con Shift (un píxel, 1 ms). La primera mitad de la perilla llega a 500 ms, para afinar los tiempos cortos. Arranca en 370 ms, como antes.
- **Guardado, versión 4:** las perillas se guardan de 0 a 100, así que al abrir un proyecto o una performance de antes se busca la posición que da los mismos Hz o ms (`fx::deAntes`). 🟡 La automatización ya grabada en FL sobre Octave, Tone del Drive, Rate del Crush o Time del Delay no se puede convertir: queda corrida.
- **Main sin el dibujo del algoritmo:** se sigue viendo en Edit.
- El recorrido del audio del diseño incluye los efectos.

Pruebas: `ctest` 5 de 5 con la comparación con Dexed; `prueba_ventana` y `prueba_plugin`, todo bien, 8 a la vez sin bloques tarde. ✅ Instalado en FL (`0722eae8…`; la anterior, `26e8a968…`, en `build/instalado-fase-6d`).

Pendiente: el Chorus no convence del todo a Gary (valores de arranque u otro algoritmo).

Fase terminada: Gary la da por cerrada el 21 de diciembre de 2026. Puede haber cambios más adelante.
