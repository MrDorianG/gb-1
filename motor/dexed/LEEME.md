# Motor de Dexed

De [Dexed](https://github.com/asb2m10/dexed) 1.1.1, commit `c314161`: las carpetas `source/msfa` y `source/engine/EngineMkI`. Cada archivo conserva su licencia; la Apache 2.0 está en `LICENSE-APACHE.txt`. Dexed se distribuye bajo GPL v3.

Cambios de GB-1:

- `lfo.h`, `env.h`, `pitchenv.h`, `dx7note.h` y `controllers.h`: las variables que quedaban sin valor empiezan en cero. Sin eso, el mismo preset podía sonar distinto cada vez.
- `freqlut`, `lfo`, `pitchenv` y `env`: las tablas que dependen de la frecuencia son de cada hilo. En Dexed son comunes a todo el programa, y dos copias a distinta frecuencia se desafinaban.
- `env`: editar la voz no mueve la envolvente de la nota que suena, salvo que cambie algo suyo. Dexed la manda siempre al tercer tramo. Sin ediciones suena idéntico.
- `EngineMkI.cpp`: el feedback va entero en todos los algoritmos. Dexed lo divide por cuatro en el 4, el 6 y el 32, y ahí no llega a ruido. Es el único cambio que se oye sin editar la voz.
- `dx7note` y `EngineMkI`: cada nota acepta nivel, afinación y feedback con decimales, para la modulación. El nivel se resta a la salida de la envolvente desde el más alto al que llega, así una nota soltada siempre termina. Al modular, la rampa de cada tramo va sin redondear, también en los operadores que comparten feedback en los algoritmos 4 y 6. Sin modulación suena idéntico.
- `dx7note`: `desliz` suma una distancia a la altura de la nota, para el Glide; en cero no hace nada. `ligar` pasa la nota a otra tecla sin arrancar de nuevo la envolvente, para Mono.
- `porta` no cambió, pero `lado.cpp` no lo inicia: pone una velocidad inmediata. El Glide usa sus mismas velocidades, calculadas en `Lado::glide`. Va aparte para que editar la afinación de un operador no se deslice, y porque las tablas de Dexed son comunes a todo el programa.
- `freqlut`: una altura por encima de la tabla queda en la última octava, en vez de dar cualquier cosa. Con un pitch bend de 24 semitonos se puede llegar.
- `debugger/Logger.h`: vacío, porque el original depende de JUCE.
- `sustitutos/`: reemplazan a las bibliotecas de microafinación, que no usamos.
- Se quitó `tuning.cc`, que depende de JUCE.
