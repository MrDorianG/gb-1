// Toca el guion con los 32 presets de un banco en un lado de GB-1
#include "guion.h"
#include "lado.h"

int main(int, char** a)
{
	const auto d = leerArchivo(a[1]);
	const auto banco = leerBanco(d.data(), d.size());
	if(!banco) return 1;
	std::vector<float> sale;
	for(double sr : {44100., 96000.})
	{
		Lado::frecuencia(sr);
		for(Voz v : *banco)
		{
			igualarFeedback(v.p.data(), true);
			dosVueltas(v.p.data(), [&](bool entero) {
				Lado l;
				l.ponerVoz(v);
				tocarGuion(l, sale, entero);
			});
		}
	}
	double e = 0;
	for(float x : sale) e += x * x;
	std::printf("%zu muestras, energia %.0f\n", sale.size(), e);
	return e > 1 ? guardarMuestras(a[2], sale) : 1;
}
