# Cartuchos propios

Agregado del 20 de diciembre de 2026, fuera de las fases. Diseño: `docs/superpowers/specs/2026-12-20-cartuchos-propios-design.md`; plan: `docs/superpowers/plans/2026-12-20-cartuchos-propios.md`.

## Qué hace

- **+ New cartridge**, en la biblioteca, pide un nombre y crea un .syx con 32 INIT VOICE en la carpeta de los cartuchos que se ven. Sin nombre: «My cartridge»; si ya existe, «My cartridge_1», «_2»… (sin distinguir mayúsculas). Las letras que Windows no acepta se sacan. Enter crea, Escape cancela.
- **Save voice**, en Edit, pide el nombre de la voz (10 letras) y abre la biblioteca en modo guardar: «Save “NOMBRE” to». Se ven todos los cartuchos de la carpeta, los creados en GB-1 primero, y My voices (28 de diciembre; antes, sólo los propios). No están los tres que vienen adentro del plugin (GB-1 Factory, GB-1 Digital 90 y GB-1 Oddities) ni los .syx que traen algo más que un banco, porque al reescribirlos se perdería. Abre en el cartucho del que vino la voz; no hay búsqueda ni A/B.
- Tocar un lugar guarda. Si tiene una voz que no es INIT VOICE, y no es el mismo lugar del que vino la voz, primero pregunta «Replace “X” in slot N?». My voices pregunta igual si ya hay una voz con ese nombre.
- Al guardar, el lado queda en ese cartucho y ese lugar, sin «edited». Si no se pudo, la pantalla del lado dice «Could not save it».
- Si la voz no vino de un cartucho y no tenés propios, Save voice va directo a My voices.
- **Clic derecho en un cartucho** (23 de diciembre): Rename, Show file y Delete. Rename y Delete, sólo en los tuyos: `renombrarCartucho` y `borrarCartucho`. Rename nunca pisa otro y se lleva la copia `.syx.bak`; Delete pregunta y manda los dos a la papelera.

## Cómo

| Parte | Dónde |
|---|---|
| Escribir un banco de 32 voces (lo inverso de `leerBanco`) | `motor/src/voz.*`: `escribirBanco` |
| Crear, saber cuáles son tuyos, guardar en un lugar | `plugin/src/procesador.*`: `crearCartucho`, `nombreLibre`, `esMio`, `cartuchosMios`, `guardarEnCartucho` |
| Botón, nombre, modo guardar, pregunta | `plugin/src/biblioteca.*` |
| Save voice lleva a elegir dónde | `plugin/src/edicion.*` (`alElegirDestino`) y `plugin/src/ventana.cpp` |

- La lista de tus cartuchos va en los ajustes de la máquina, clave `mios` (una ruta por línea). Los que ya no existen se olvidan.
- Antes de reescribir un cartucho queda la copia anterior en `NOMBRE.syx.bak`, al lado. Si no lo creó GB-1, la primera vez queda además el original en `NOMBRE.syx.original`, que no se pisa nunca: para volver atrás, se le saca el final `.original`.
- El formato del proyecto guardado no cambió.

## Pruebas

✅ Todo pasa: `ctest` 5 de 5 (con la comparación con Dexed), `prueba_ventana` y `prueba_plugin`.

- `prueba_motor`: un banco escrito se lee igual (32 voces iniciales, 20 bancos al azar y Dexed_01). Queda con el largo, el encabezado, la suma de control y el cierre de un cartucho del DX7. Dexed_01 reescrito difiere del original en 2 de 4096 bytes: son bits que el DX7 no usa.
- `prueba_cartuchos.cpp` (corre dentro de `prueba_ventana`):
  - procesador: nombres vacíos y repetidos, letras raras, 32 INIT VOICE, guardar en un lugar sin tocar los demás y con `.bak`, guardar en uno bajado conservando el original, no escribir en uno que trae algo más que un banco, ni en uno borrado;
  - ventana: New cartridge, Escape, Save voice en todos con los tuyos primero, lugar vacío sin pregunta, ocupado con pregunta, Cancel, Replace, el mismo lugar sin pregunta, crear mientras se guarda, Back sin guardar, y Save voice en una ventana recién abierta.
- `prueba_foco`: New cartridge toma el teclado y Escape se lo devuelve al DAW.
- `prueba_edicion`: My voices sigue andando por el camino nuevo.
- Fotos revisadas: `biblioteca-nuevo.png`, `biblioteca-guardar.png`, `biblioteca-reemplazar.png`, `my-voices-guardar.png`.

Instalado en FL el 20 de diciembre (SHA-256 26e8a968…; la versión anterior, dc43ced2…, quedó en `build/instalado-fase-6c`). Probado por Gary.

## Decisiones

- En modo guardar no hay búsqueda: buscar llevaría a tocar presets en vez de lugares.
- Edit ya no dice «Replace» al escribir el nombre: recién en la biblioteca se sabe dónde va.
- Con la pregunta arriba, las filas se achican para que las 32 queden a la vista.
