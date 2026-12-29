// Lo que GB-1 toma de Surge: las formas del Drive (sst-waveshapers), los filtros del Filter y el sobremuestreo (sst-filters),
// con sst-basic-blocks. Todo GPL v3, de github.com/surge-synthesizer, en ../terceros sin cambios.
// Va aparte para que sus encabezados no entren en el resto del motor.
#pragma once

namespace fx::surge
{
constexpr int Formas = 12, Filtros = 13, Tramo = 64;
extern const char* const NombreForma[Formas];
extern const char* const NombreFiltro[Filtros];

struct Estado;	// de cada instancia: el waveshaper, el sobremuestreo, el filtro y la memoria del comb
struct Coefs;	// de cada módulo: los coeficientes del filtro, que comparten A y B
Estado* nuevoEstado();
void borrar(Estado*);
void limpiar(Estado*);
Coefs* nuevosCoefs();
void borrar(Coefs*);

// Drive: ganancia muestra a muestra. Pasa dos veces más rápido por dentro, para que no se doblen los agudos.
void distorsionar(Estado*, int forma, const float (&x)[2][Tramo], const float (&ganancia)[Tramo], float (&y)[2][Tramo]);

// Filter, en cada tramo: empezar una vez, filtrar cada instancia que suena, y terminar.
void empezar(Coefs*, double sr, int filtro, float hz, float resonancia, bool deNuevo, bool directo = false);	// deNuevo: sin deslizarse desde lo anterior; directo: llega en este tramo
void filtrar(Coefs*, Estado*, int filtro, const float (&x)[2][Tramo], float (&y)[2][Tramo]);
void terminar(Coefs*);

// Filter por nota: las 16 de un lado, cada una con su corte. Surge calcula de a cuatro, y cada nota es mono.
constexpr int Notas = 16;
struct Coro;
Coro* nuevoCoro();
void borrar(Coro*);
void limpiar(Coro*, int nota);	// la próxima vez arranca ya en su lugar
void filtrar(Coro*, double sr, int filtro, const bool (&suena)[Notas], const float (&hz)[Notas], const float (&resonancia)[Notas], float (&x)[Notas][Tramo]);	// deja lo filtrado en x

// Para dibujar lo que hacen de verdad
void curvaDrive(int forma, float ganancia, int n, float* y);								// con la entrada de -1 a 1
void respuestaFiltro(int filtro, float hz, float resonancia, double sr, int n, float* db);	// de 20 Hz a 20 kHz
}
