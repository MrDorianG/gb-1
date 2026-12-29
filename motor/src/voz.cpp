#include "voz.h"

#include <algorithm>

namespace
{
// El nivel de salida y la frecuencia fina llegan a 127: hay cartuchos que se pasan de 99, y Dexed los toca así
constexpr uint8_t MaxOp[21] = {99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 127, 1, 31, 127, 14};
constexpr uint8_t MaxComun[19] = {99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48};

Voz desarmar(const uint8_t* b)
{
	Voz v;
	for(int op = 0; op < 6; ++op)
	{
		const uint8_t* s = b + op * 17;
		uint8_t* d = v.p.data() + op * 21;
		std::copy_n(s, 11, d);
		d[11] = s[11] & 3;			// curvas
		d[12] = s[11] >> 2 & 3;
		d[13] = s[12] & 7;			// rapidez según la tecla
		d[20] = s[12] >> 3 & 15;	// desafinación
		d[14] = s[13] & 3;			// LFO sobre el volumen
		d[15] = s[13] >> 2 & 7;		// fuerza al tocar
		d[16] = s[14];
		d[17] = s[15] & 1;			// relación o frecuencia fija
		d[18] = s[15] >> 1 & 31;
		d[19] = s[16];
	}
	uint8_t* d = v.p.data();
	std::copy_n(b + 102, 8, d + 126);	// envolvente de tono
	d[134] = b[110] & 31;
	d[135] = b[111] & 7;
	d[136] = b[111] >> 3 & 1;
	std::copy_n(b + 112, 4, d + 137);	// LFO
	d[141] = b[116] & 1;
	d[142] = b[116] >> 1 & 7;
	d[143] = b[116] >> 4 & 7;
	std::copy_n(b + 117, 11, d + 144);	// transporte y nombre
	d[155] = 63;
	sanear(v);
	return v;
}

// Lo inverso de desarmar: 128 bytes empacados
void armar(Voz v, uint8_t* b)
{
	sanear(v);
	const uint8_t* s = v.p.data();
	for(int op = 0; op < 6; ++op, s += 21)
	{
		uint8_t* d = b + op * 17;
		std::copy_n(s, 11, d);
		d[11] = uint8_t(s[11] | s[12] << 2);
		d[12] = uint8_t(s[13] | s[20] << 3);
		d[13] = uint8_t(s[14] | s[15] << 2);
		d[14] = s[16];
		d[15] = uint8_t(s[17] | s[18] << 1);
		d[16] = s[19];
	}
	const uint8_t* c = v.p.data();
	std::copy_n(c + 126, 8, b + 102);
	b[110] = c[134];
	b[111] = uint8_t(c[135] | c[136] << 3);
	std::copy_n(c + 137, 4, b + 112);
	b[116] = uint8_t(c[141] | c[142] << 1 | c[143] << 4);
	std::copy_n(c + 144, 11, b + 117);
}
}

std::vector<uint8_t> escribirBanco(const Banco& banco)
{
	std::vector<uint8_t> r{0xf0, 0x43, 0, 9, 0x20, 0};
	r.resize(6 + 4096);
	for(int i = 0; i < 32; ++i)
		armar(banco[size_t(i)], r.data() + 6 + i * 128);
	int suma = 0;
	for(size_t i = 6; i < r.size(); ++i)
		suma += r[i] &= 127;
	r.push_back(uint8_t(-suma & 127));
	r.push_back(0xf7);
	return r;
}

Voz::Voz()
{
	static constexpr uint8_t Op[21] = {99, 99, 99, 99, 99, 99, 99, 0, 39, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 7};
	static constexpr uint8_t Comun[30] = {99, 99, 99, 99, 50, 50, 50, 50, 0, 0, 1, 35, 0, 0, 0, 1, 0, 3, 24,
		'I', 'N', 'I', 'T', ' ', 'V', 'O', 'I', 'C', 'E', 63};
	for(int op = 0; op < 6; ++op)
		std::copy_n(Op, 21, p.begin() + op * 21);
	std::copy_n(Comun, 30, p.begin() + 126);
	p[5 * 21 + 16] = 99;	// sólo se oye el operador 1
}

std::string Voz::nombre() const
{
	return {p.begin() + 145, p.begin() + 155};
}

int tope(int i) { return i < 126 ? std::min<int>(MaxOp[i % 21], 99) : MaxComun[i - 126]; }

bool modulable(int i)
{
	if(i < 0 || i > 144)
		return false;
	const int k = i % 21;
	return i < 126 ? k != 11 && k != 12 && k != 17 : i != 134 && i != 136 && i != 141 && i != 142;
}

void sanear(Voz& v)
{
	for(int i = 0; i < 126; ++i)
		v.p[i] = std::min(v.p[i], MaxOp[i % 21]);
	for(int i = 0; i < 19; ++i)
		v.p[126 + i] = std::min(v.p[126 + i], MaxComun[i]);
	for(int i = 145; i < 155; ++i)
		if(v.p[i] < 32 || v.p[i] > 126)
			v.p[i] = ' ';
	v.p[155] &= 63;
}

std::optional<Banco> leerBanco(const uint8_t* datos, size_t largo)
{
	const uint8_t* voces = nullptr;
	if(largo == 4096 && datos[0] != 0xf0)
		voces = datos;
	for(size_t i = 0; !voces && i + 6 + 4096 <= largo; ++i)
		if(datos[i] == 0xf0 && datos[i + 1] == 0x43 && datos[i + 3] == 9 && datos[i + 4] == 0x20 && datos[i + 5] == 0)
			voces = datos + i + 6;
	if(!voces)
		return {};

	Banco b;
	for(int i = 0; i < 32; ++i)
		b[i] = desarmar(voces + i * 128);
	return b;
}

bool soloUnBanco(const uint8_t* d, size_t largo)
{
	return largo == 4104 && d[0] == 0xf0 && d[1] == 0x43 && d[3] == 9 && d[4] == 0x20 && d[5] == 0 && d[4103] == 0xf7;
}

std::vector<uint8_t> escribirVoz(const Voz& v)
{
	std::vector<uint8_t> r{0xf0, 0x43, 0, 0, 1, 0x1b};
	int suma = 0;
	for(int i = 0; i < 155; ++i)
	{
		r.push_back(v.p[i] & 127);
		suma += r.back();
	}
	r.push_back(uint8_t(-suma & 127));
	r.push_back(0xf7);
	r.insert(r.end(), {0xf0, 0x43, 0x10, 1, 0x1b, uint8_t(v.p[155] & 63), 0xf7});
	return r;
}

std::optional<Voz> leerVoz(const uint8_t* d, size_t largo)
{
	for(size_t i = 0; i + 6 + 155 <= largo; ++i)
	{
		if(d[i] != 0xf0 || d[i + 1] != 0x43 || d[i + 2] > 15 || d[i + 3] != 0 || d[i + 4] != 1 || d[i + 5] != 0x1b)
			continue;
		Voz v;
		std::copy_n(d + i + 6, 155, v.p.begin());
		v.p[155] = 63;
		for(size_t k = i + 6 + 155; k + 7 <= largo; ++k)
			if(d[k] == 0xf0 && d[k + 1] == 0x43 && d[k + 2] >> 4 == 1 && d[k + 3] == 1 && d[k + 4] == 0x1b)
				v.p[155] = d[k + 5];
		sanear(v);
		return v;
	}
	return {};
}
