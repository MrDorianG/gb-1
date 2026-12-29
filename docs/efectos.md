# Datos de los efectos (fase 6)

20 de diciembre de 2026. Es la propuesta que muestra la maqueta. Todavía no hay código ni se escuchó nada.

## Cómo funcionan los seis lugares

- Van en fila, del 1 al 6. Hasta el 22 de diciembre eran cuatro. Cada uno lleva cualquier efecto, o ninguno, y se puede repetir.
- Cada lugar elige quién pasa: A, B o los dos. El que no pasa sigue igual hasta el lugar siguiente.
- A y B son dos cadenas que se suman al final. El plugin las junta antes cuando eso no cambia el sonido: ver «A + B».
- Van después de Volume y Pan. Por eso Volume también cambia cuánto ensucia un Drive.
- Se guardan con la performance y con el proyecto. Los proyectos que ya existen abren con los lugares que no tenían vacíos y suenan igual.

## A + B (aprobado ✅, hecho en la primera parte)

Para los botones no cambia nada. Por dentro, el plugin busca el último módulo prendido que obliga a tener A y B separados. Desde ahí las suma, y los módulos siguientes corren una sola vez.

Obligan a separar:

- Un módulo puesto sólo en A o sólo en B.
- Drive y Crush, y los tipos de Filter que saturan. Distorsionar la mezcla no suena igual que distorsionar cada lado y después sumar.

En Chorus, Phaser, Tremolo, EQ, Delay, Reverb y los filtros limpios, procesar la mezcla da lo mismo que procesar cada lado y sumar, siempre que los dos lados compartan el movimiento. Por eso juntarlos no se escucha.

| Cadena | Qué corre doble |
|---|---|
| Chorus, Delay y Reverb en A + B | Nada |
| Drive en A + B, después Chorus, Delay y Reverb en A + B | Sólo Drive |
| Chorus en A + B, después Reverb sólo en B | Chorus |

Se descartó mezclar siempre en A + B: después ya no se podría mandar sólo un lado al módulo siguiente. También que Drive se mezcle cuando puede: su sonido cambiaría al tocar un módulo que está más adelante.

Al programarlo: si la unión cambia de lugar mientras suena, dejar terminar las colas de Delay y Reverb, sin clic. Una prueba compara el sonido con y sin la unión.

## Los once

Dos perillas grandes cada uno, y dos o tres chicas. Los rangos son propuestas, para ajustar al escuchar.

| Efecto | Grandes | Chicas | Para qué en un DX |
|---|---|---|---|
| Chorus | Rate 0,05 a 10 Hz · Mix | Depth · Width · Tone · Low Cut, Off a 8 kHz | Ensanchar pianos y pads |
| Phaser | Rate 0,05 a 10 Hz · Mix | Depth · Feedback, −100 a +100 % · Center 100 Hz a 8 kHz · Stereo | Movimiento en pads y cuerdas |
| Flanger | Rate 0,05 a 10 Hz · Mix | Depth · Feedback, −100 a +100 % · Center 60 Hz a 4 kHz · Stereo | Barridos metálicos |
| Tremolo | Rate 0,05 a 10 Hz · Depth | Shape, mezcla entre cinco ondas · Stereo · Mix | Piano eléctrico, también de lado a lado |
| Drive | Drive · Mix | Type, doce formas, con su botón · Tone 300 Hz a 18 kHz · Level +16 a -24 dB. Drive llega a 48 dB, y el volumen se compensa solo | Bajos y órganos |
| EQ | Low ±15 dB · High ±15 dB | Mid ±15 dB · Mid Freq 200 Hz a 6 kHz · Mid Q 0,3 a 18 · Level ±12 dB | Domar agudos y dar cuerpo |
| Compressor | En su pantalla: umbral y razón de bajar y de subir, por banda | Modo: 3 Bands, 2 Bands, 1 Band o Limiter · volumen por banda ±24 dB · Attack 0,1 a 100 ms · Release 1 a 1000 ms · Mix · Split 80 Hz a 5 kHz · Gain ±24 dB y Ceiling -24 a 0 dB | Emparejar el volumen entre efectos |
| Filter | Cutoff 20 Hz a 20 kHz · Resonance | Type, trece filtros, con su botón · Mix · Level -24 a +6 dB | Suavizar el brillo del FM y barridos |
| Delay | Time 10 ms a 2 s, de a 1 ms · Mix | Feedback · Ping Pong · Tone · Low Cut, Off a 8 kHz | Campanas y melodías |
| Reverb | Decay 0,3 a 12 s · Mix | Size · Pre-delay 0 a 100 ms · Damp · Low Cut, Off a 8 kHz | Dar espacio |
| Crush | Bits 4 a 16 · Mix | Rate 30 Hz a 48 kHz · Level ±12 dB | Suciedad digital |

Chorus, Phaser, Flanger, Tremolo y Delay tienen **Tempo sync**: siguen el tempo del proyecto, de 1/32 a cuatro compases. Menos en el Delay, la punta más lenta es Freeze: la onda queda quieta.

### Detalles pedidos por Gary

- **Phaser:** la pantalla muestra su respuesta y se mueve sola, a la velocidad de Rate. Center es el medio del recorrido y Depth, cuánto se aleja. Es la misma cuenta que hace el phaser de JUCE. Stereo adelanta el izquierdo hasta media vuelta, como en el Tremolo; el derecho queda quieto.
- **Tremolo, Shape:** Sine, Tri, Saw, Sqr y Pulse. Entre una y otra se mezclan, como en una tabla de ondas.
- **Tremolo, Stereo:** adelanta el canal izquierdo hasta medio ciclo. El derecho queda quieto, y así se dibujan L y R.
- **Drive, Type:** Soft, OJD, Hard, Asymmetric, Fuzz, Full Wave, Half Wave, Single Fold, Double Fold, West Coast, Sine y Digital. La pantalla dibuja la curva de cada una; la del Fuzz es aproximada, porque el original usa un azar propio.
- **Filter por nota:** si es el primer efecto de ese lado y lo mueve algo propio de cada nota, cada una tiene su filtro. Ver `pendientes.md`, 23 de diciembre.
- **Filter, Type:** LP 12 dB, LP 24 dB, LP Vintage Ladder, LP OB-Xd 24 dB, LP K35, LP Diode Ladder, HP 12 dB, HP 24 dB, BP 12 dB, BP 24 dB, Notch 12 dB, Comb + y Comb −. En la maqueta, las curvas son orientativas; en el plugin se calculan del filtro real.
- **Delay:** Tone no cambia el dibujo. Recuerda 8 segundos: dos compases entran desde 60 BPM y cuatro, desde 120; más lento, usa la mitad.
- **Low Cut, en Chorus, Delay y Reverb:** sólo sobre el sonido del efecto. Afina las rayas del dibujo.
- **A + B:** el módulo y su botón van en blanco.

## De dónde sale cada uno

Licencias leídas en cada repositorio. GB-1 es GPL v3: puede incluir código MIT, conservando el aviso de su autor. La copia de JUCE del proyecto ya se usa bajo GPL v3.

| Efecto | Primera opción | Licencia | Alternativa |
|---|---|---|---|
| Chorus | ✅ Adaptado del Ensemble de [Rings](https://github.com/pichenettes/eurorack), Mutable Instruments | MIT | `juce::dsp::Chorus` |
| Phaser | `juce::dsp::Phaser`, ya está en el proyecto | GPL v3 | [DaisySP](https://github.com/electro-smith/DaisySP), MIT |
| Flanger | ✅ Adaptado del de [Surge](https://github.com/surge-synthesizer/sst-effects), con una voz | GPL v3 | Propio |
| Tremolo | Propio, es una cuenta corta | — | DaisySP, MIT |
| Drive | [sst-waveshapers](https://github.com/surge-synthesizer/sst-waveshapers), de Surge, con el sobremuestreo de sst-filters | GPL v3 | Overdrive de Plaits, MIT |
| EQ | Filtros de JUCE | GPL v3 | — |
| Compressor | ✅ Adaptado del de [Vital](https://github.com/mtytel/vital); 2 Bands, 1 Band y Limiter son propios | GPL v3 | Propio |
| Filter | [sst-filters](https://github.com/surge-synthesizer/sst-filters), de Surge: trae 42 tipos | GPL v3 | `juce::dsp::LadderFilter` |
| Delay | ✅ Propio, en el motor (sin JUCE) | GPL v3 | [Airwindows](https://github.com/airwindows/airwindows), MIT |
| Reverb | ✅ Adaptada de la [Reverb de Clouds](https://github.com/pichenettes/eurorack/blob/master/clouds/dsp/fx/reverb.h), Mutable Instruments | MIT | `juce::dsp::Reverb`, basada en Freeverb |
| Crush | Propio | — | Reductor de Plaits, MIT |

[sst-effects](https://github.com/surge-synthesizer/sst-effects), los efectos de Surge, también es GPL v3. Queda como alternativa si alguno no convence; necesita otras dos bibliotecas de Surge. No se copian nombres ni paneles de equipos comerciales.

## Viabilidad de los cambios del 20 de diciembre

| Cambio | Se puede | Cómo |
|---|---|---|
| Formas de Surge en Drive | ✅ Sí | Trae unas 40. Es GPL v3 y C++20, como GB-1, y son sólo archivos para incluir. Compila acá sin SIMDe |
| Mezcla de ondas en Tremolo | Sí | Código propio: se calculan las dos ondas vecinas y se mezclan |
| Mix en Tremolo | Sí | Con Depth al máximo, baja el efecto sin tocar la forma |
| Stereo mueve sólo L | Sí | El canal izquierdo lee la onda adelantada |
| Phaser animado | Sí | El plugin tiene que pasarle a la ventana el punto del recorrido, para que coincida con lo que suena. El de JUCE no lo informa: hay que llevar esa cuenta aparte o usar un phaser propio |
| Crush sin Tone, Delay sin ese dibujo | Sí | Es sacar |

Sin confirmar: Saw, Sqr y Pulse saltan de golpe y pueden hacer clic. Se suaviza apenas el salto.

## Para comprobar al programarlos

- **Reverb y Chorus de Mutable:** están pensados para la frecuencia de muestreo de su módulo. Hay que adaptarlos para que suenen igual de 44,1 a 192 kHz.
- **Drive:** ✅ el corrimiento fijo se saca con un filtro en 10 Hz; cambiar Type pasa por el fundido de 10 ms.
- **Drive y Crush:** ✅ Drive trabaja al doble de frecuencia por dentro; en Crush parte de ese ruido es la gracia.
- **Filter:** ✅ Cutoff y Type sin clic, y ninguno de los trece se dispara con Resonance al máximo.
- **Delay:** mover Time sin chasquidos.
- **Cambiar de efecto mientras suena:** sin clics y sin pedir memoria en el hilo de audio.
- **Cola al parar:** avisarle al DAW cuánto duran Delay y Reverb, o el exportado los corta.
- **Costo:** ✅ Drive 1,5 %, Filter 0,8 % de un núcleo; Drive, Filter, Drive, Filter, 3,2 %. Con seis lugares: tres Drive y tres Filter, 4,6 %; seis Reverb por separado, 4,3 %.
- **Automatización:** cada lugar tiene cinco valores con nombre fijo (`fx1_p1`…). En Drive y Filter, uno es Type. Lo que mueve cada una depende del efecto elegido.
- **Guardado:** ✅ no hizo falta cambiar de versión. La mezcla ya se guardaba por nombre: los 40 controles nuevos se suman, y un proyecto anterior abre con los cuatro lugares vacíos.

## Orden propuesto

1. ✅ Los cuatro lugares, el recorrido de A y B, el guardado y la pestaña, con Chorus, Delay y Reverb (ver `fase-6.md`). Instalado.
2. ✅ Phaser, Tremolo, EQ y Crush, y después Drive y Filter con Surge (ver `fase-6.md`).
3. Medir el costo y probar en FL.
