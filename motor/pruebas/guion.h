#pragma once
#include <cstdio>
#include <cstdint>
#include <vector>

// Lo mismo para GB-1 y para el código de Dexed. S tiene notaOn, notaOff, pedal, rueda, bend y bloque.
// Si no es entero, toca dieciséis notas y no reusa ninguna voz. Ver dosVueltas.
template<class S> void tocarGuion(S& s, std::vector<float>& sale, bool entero)
{
	float b[64];
	auto esperar = [&](int bloques) { while(bloques--) { s.bloque(b); sale.insert(sale.end(), b, b + 64); } };
	for(int n : {48, 55, 60, 64}) s.notaOn(n, 100);
	esperar(400);
	s.notaOn(60, 70);			// la misma tecla otra vez
	s.rueda(127); esperar(200);
	s.rueda(0); s.bend(16383); esperar(60); s.bend(0); esperar(60); s.bend(8192);
	for(int n : {48, 55, 60, 64, 60}) s.notaOff(n);
	esperar(150);
	s.pedal(true);
	const int notas = entero ? 24 : 11;	// ya van cinco
	for(int i = 0; i < notas; ++i) { s.notaOn(36 + i * 2, 20 + i * 4); esperar(6); if(i % 3) s.notaOff(36 + i * 2); }
	esperar(150);
	s.pedal(false); esperar(100);
	for(int i = 0; i < notas; ++i) s.notaOff(36 + i * 2);
	esperar(200);
	for(int i = 0; i < 8 && entero; ++i) { s.notaOn(72, 127); esperar(5); s.notaOff(72); esperar(3); }
	esperar(300);
}

// Con Osc Sync, GB-1 arranca de cero también las voces que reusa, y Dexed no. Entonces cada preset se toca
// dos veces: como es, sin reusar voces, y sin Osc Sync, reusándolas. Las dos tienen que sonar idéntico.
template<class F> void dosVueltas(uint8_t* p, F tocar)
{
	tocar(false);
	p[136] = 0;
	tocar(true);
}

// En los algoritmos 4, 6 y 32 Dexed divide el feedback por cuatro y GB-1 no: 7 allá es 5 acá.
// 1 y 2 no tienen equivalente: van en 0 los dos. Con eso tienen que sonar idéntico.
inline void igualarFeedback(uint8_t* p, bool gb1)
{
	if(p[134] != 3 && p[134] != 5 && p[134] != 31) return;
	if(p[135] < 3) p[135] = 0;
	else if(gb1) p[135] -= 2;
}

inline std::vector<uint8_t> leerArchivo(const char* ruta)
{
	std::vector<uint8_t> d;
	if(FILE* f = std::fopen(ruta, "rb"))
	{
		for(int c; (c = std::fgetc(f)) != EOF;) d.push_back(uint8_t(c));
		std::fclose(f);
	}
	return d;
}

inline int guardarMuestras(const char* ruta, const std::vector<float>& x)
{
	FILE* f = std::fopen(ruta, "wb");
	if(!f) return 1;
	const bool bien = std::fwrite(x.data(), 4, x.size(), f) == x.size();
	return std::fclose(f) == 0 && bien ? 0 : 1;
}
