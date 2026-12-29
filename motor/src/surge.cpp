// Drive y Filter con el código de Surge. Licencia: GPL v3, como sst-waveshapers, sst-filters y sst-basic-blocks.
#include "surge.h"

#include "sst/filters.h"
#include "sst/filters/HalfRateFilter.h"
#include "sst/waveshapers.h"

#include <cmath>
#include <complex>
#include <memory>
#include <vector>

namespace fx::surge
{
namespace sf = sst::filters;
namespace sw = sst::waveshapers;
using W = sw::WaveshaperType;

namespace
{
const W Forma[Formas] = {W::wst_soft, W::wst_ojd, W::wst_hard, W::wst_asym, W::wst_fuzz, W::wst_fwrectify,
						 W::wst_poswav, W::wst_singlefold, W::wst_dualfold, W::wst_westfold, W::wst_sine, W::wst_digital};
struct Tipo { sf::FilterType tipo; sf::FilterSubType sub; };
const Tipo Filtro[Filtros] = {
	{sf::fut_lp12, sf::st_Standard}, {sf::fut_lp24, sf::st_Standard}, {sf::fut_vintageladder, sf::st_vintage_type1_compensated},
	{sf::fut_obxd_4pole, sf::st_obxd4pole_24dB}, {sf::fut_k35_lp, sf::st_k35_mild}, {sf::fut_diode, sf::st_diode_24dB},
	{sf::fut_hp12, sf::st_Standard}, {sf::fut_hp24, sf::st_Standard}, {sf::fut_bp12, sf::st_Standard}, {sf::fut_bp24, sf::st_Standard},
	{sf::fut_notch12, sf::st_Notch}, {sf::fut_comb_pos, sf::st_comb_pos_50}, {sf::fut_comb_neg, sf::st_comb_pos_50}};
constexpr int LargoComb = sf::utilities::MAX_FB_COMB + sf::utilities::SincTable::FIRipol_N;

float nota(float hz) { return 12 * std::log2(hz / 440); }	// Surge mide la frecuencia en notas, con La 440 en 0
}

const char* const NombreForma[Formas] = {"Soft", "OJD", "Hard", "Asymmetric", "Fuzz", "Full Wave", "Half Wave", "Single Fold",
										 "Double Fold", "West Coast", "Sine", "Digital"};
const char* const NombreFiltro[Filtros] = {"LP 12 dB", "LP 24 dB", "LP Vintage Ladder", "LP OB-Xd 24 dB", "LP K35", "LP Diode Ladder",
										   "HP 12 dB", "HP 24 dB", "BP 12 dB", "BP 24 dB", "Notch 12 dB", "Comb +", "Comb \xe2\x88\x92"};

struct alignas(16) Estado
{
	sw::QuadWaveshaperState forma{};
	sf::HalfRate::HalfRateFilter sube{6, true}, baja{6, true};
	sf::QuadFilterUnitState filtro{};
	std::vector<float> comb = std::vector<float>(size_t(4 * LargoComb));
	int ultimaForma = -1;
};

struct Coefs
{
	sf::FilterCoefficientMaker<> hace;
	double sr = 0;
	int filtro = -1;
};

Estado* nuevoEstado()
{
	auto* e = new Estado;
	limpiar(e);
	return e;
}
void borrar(Estado* e) { delete e; }
Coefs* nuevosCoefs() { return new Coefs; }
void borrar(Coefs* c) { delete c; }

void limpiar(Estado* e)
{
	e->sube.reset();
	e->baja.reset();
	e->ultimaForma = -1;
	std::fill(e->comb.begin(), e->comb.end(), 0.f);
	auto& f = e->filtro;
	for(int i = 0; i < 4; ++i)
	{
		f.DB[i] = e->comb.data() + i * LargoComb;
		f.active[i] = int(0xffffffff);
		f.WP[i] = 0;
	}
	std::fill(f.R, f.R + sf::n_filter_registers, SIMD_MM(setzero_ps)());
}

// ---- Drive -----------------------------------------------------------------

void distorsionar(Estado* e, const int forma, const float (&x)[2][Tramo], const float (&ganancia)[Tramo], float (&y)[2][Tramo])
{
	if(forma != e->ultimaForma)
	{
		float r[sw::n_waveshaper_registers];
		sw::initializeWaveshaperRegister(Forma[forma], r);
		for(int i = 0; i < sw::n_waveshaper_registers; ++i)
			e->forma.R[i] = SIMD_MM(set1_ps)(r[i]);
		e->forma.init = SIMD_MM(cmpeq_ps)(SIMD_MM(setzero_ps)(), SIMD_MM(setzero_ps)());
		e->ultimaForma = forma;
	}
	const auto f = sw::GetQuadWaveshaper(Forma[forma]);
	alignas(16) float l[Tramo], r[Tramo], L[2 * Tramo], R[2 * Tramo];
	std::copy(x[0], x[0] + Tramo, l);
	std::copy(x[1], x[1] + Tramo, r);
	e->sube.process_block_U2_fullscale(l, r, L, R, 2 * Tramo);
	for(int i = 0; i < 2 * Tramo; ++i)
	{
		alignas(16) float v[4] = {L[i], R[i], 0, 0};
		float g = ganancia[i / 2];
		if(Forma[forma] == W::wst_asym)	// la de Surge crece sin techo del lado negativo: se frena antes de que se dispare
		{
			v[0] = std::clamp(v[0] * g, -3.f, 3.f);
			v[1] = std::clamp(v[1] * g, -3.f, 3.f);
			g = 1;
		}
		const auto o = f(&e->forma, SIMD_MM(load_ps)(v), SIMD_MM(set1_ps)(g));
		SIMD_MM(store_ps)(v, o);
		L[i] = v[0];
		R[i] = v[1];
	}
	e->baja.process_block_D2(L, R, 2 * Tramo);
	std::copy(L, L + Tramo, y[0]);
	std::copy(R, R + Tramo, y[1]);
}

void curvaDrive(const int forma, const float ganancia, const int n, float* y)
{
	sw::QuadWaveshaperState s{};
	float r[sw::n_waveshaper_registers];
	sw::initializeWaveshaperRegister(Forma[forma], r);
	for(int i = 0; i < sw::n_waveshaper_registers; ++i)
		s.R[i] = SIMD_MM(set1_ps)(r[i]);
	s.init = SIMD_MM(cmpeq_ps)(SIMD_MM(setzero_ps)(), SIMD_MM(setzero_ps)());
	const auto f = sw::GetQuadWaveshaper(Forma[forma]);
	for(int i = -8; i < n; ++i)	// algunas recuerdan la muestra anterior: arranca un poco antes
	{
		float x = -1 + 2 * float(std::max(i, 0)) / float(n - 1), g = ganancia;
		if(Forma[forma] == W::wst_asym)
		{
			x = std::clamp(x * g, -3.f, 3.f);
			g = 1;
		}
		alignas(16) float v[4] = {x, x, x, x};
		SIMD_MM(store_ps)(v, f(&s, SIMD_MM(load_ps)(v), SIMD_MM(set1_ps)(g)));
		if(i >= 0)
			y[i] = v[0];
	}
}

// ---- Filter ----------------------------------------------------------------

void empezar(Coefs* c, const double sr, const int filtro, const float hz, const float resonancia, const bool deNuevo, const bool directo)
{
	const bool otro = deNuevo || sr != c->sr || filtro != c->filtro;
	if(otro)
	{
		c->hace.Reset();
		c->hace.setSampleRateAndBlockSize(float(sr), Tramo);
		c->sr = sr;
		c->filtro = filtro;
	}
	// Surge promedia cada cambio: suma un quinto de lo nuevo a lo de antes, y tarda unos 6 ms. Con lo de antes en cero queda sólo ese quinto.
	const bool salta = directo && !otro;
	if(salta)
		std::fill(std::begin(c->hace.tC), std::end(c->hace.tC), 0.f);
	c->hace.MakeCoeffs(nota(std::min(hz, float(.45 * sr))), resonancia, Filtro[filtro].tipo, Filtro[filtro].sub, nullptr, false);
	if(salta)
		for(int i = 0; i < sf::n_cm_coeffs; ++i)
		{
			c->hace.tC[i] *= 5;
			c->hace.dC[i] = (c->hace.tC[i] - c->hace.C[i]) / Tramo;
		}
}

void filtrar(Coefs* c, Estado* e, const int filtro, const float (&x)[2][Tramo], float (&y)[2][Tramo])
{
	c->hace.updateState(e->filtro);
	const auto f = sf::GetQFPtrFilterUnit(Filtro[filtro].tipo, Filtro[filtro].sub);
	if(!f)
		return;
	for(int k = 0; k < Tramo; ++k)
	{
		alignas(16) float v[4] = {x[0][k], x[1][k], 0, 0};
		SIMD_MM(store_ps)(v, f(&e->filtro, SIMD_MM(load_ps)(v)));
		y[0][k] = v[0];
		y[1][k] = v[1];
	}
}

void terminar(Coefs* c)
{
	for(int i = 0; i < sf::n_cm_coeffs; ++i)	// como hace cada filtro con su copia, muestra a muestra
		c->hace.C[i] += c->hace.dC[i] * Tramo;
}

// Las notas del 0 al 3 van en el primer grupo, y así
struct Coro
{
	struct alignas(16) Grupo { sf::QuadFilterUnitState f{}; } g[Notas / 4];
	Coefs c[Notas];
	bool nueva[Notas];
	std::vector<float> comb = std::vector<float>(size_t(Notas * LargoComb));
};
Coro* nuevoCoro()
{
	auto* c = new Coro;
	for(int n = 0; n < Notas; ++n)
	{
		auto& f = c->g[n / 4].f;
		f.DB[n % 4] = c->comb.data() + n * LargoComb;
		f.active[n % 4] = int(0xffffffff);
		limpiar(c, n);
	}
	return c;
}
void borrar(Coro* c) { delete c; }

void limpiar(Coro* c, const int n)
{
	auto& f = c->g[n / 4].f;
	f.WP[n % 4] = 0;
	std::fill_n(f.DB[n % 4], LargoComb, 0.f);
	const auto cero = [&](auto& r) {
		alignas(16) float v[4];
		SIMD_MM(store_ps)(v, r);
		v[n % 4] = 0;
		r = SIMD_MM(load_ps)(v);
	};
	for(auto& r : f.R) cero(r);
	for(auto& r : f.C) cero(r);
	for(auto& r : f.dC) cero(r);
	c->nueva[n] = true;
}

void filtrar(Coro* c, const double sr, const int filtro, const bool (&suena)[Notas], const float (&hz)[Notas], const float (&resonancia)[Notas], float (&x)[Notas][Tramo])
{
	const auto pasa = sf::GetQFPtrFilterUnit(Filtro[filtro].tipo, Filtro[filtro].sub);
	if(!pasa)
		return;
	for(int g = 0; g < Notas / 4; ++g)
	{
		const int n = g * 4;
		if(!suena[n] && !suena[n + 1] && !suena[n + 2] && !suena[n + 3])
			continue;
		auto& f = c->g[g].f;
		for(int i = n; i < n + 4; ++i)
			if(suena[i])
			{
				empezar(&c->c[i], sr, filtro, hz[i], resonancia[i], c->nueva[i], true);
				c->nueva[i] = false;
				c->c[i].hace.updateState(f, i - n);
				terminar(&c->c[i]);
			}
		for(int k = 0; k < Tramo; ++k)
		{
			alignas(16) float v[4] = {x[n][k], x[n + 1][k], x[n + 2][k], x[n + 3][k]};
			SIMD_MM(store_ps)(v, pasa(&f, SIMD_MM(load_ps)(v)));
			for(int i = 0; i < 4; ++i)
				x[n + i][k] = v[i];
		}
		for(int i = n; i < n + 4; ++i)
			if(suena[i] && !std::isfinite(x[i][Tramo - 1]))
			{
				std::fill_n(x[i], Tramo, 0.f);
				limpiar(c, i);
			}
	}
}

void respuestaFiltro(const int filtro, const float hz, const float resonancia, const double sr, const int n, float* db)
{
	// Un golpe chico, para que los que saturan respondan como si no, y su eco medido en cada frecuencia.
	// Va en la segunda muestra: algunos filtros de Surge arrancan sus registros en la primera.
	constexpr int Largo = 8192;
	auto c = std::make_unique<Coefs>();
	auto e = std::unique_ptr<Estado, void (*)(Estado*)>(nuevoEstado(), borrar);
	std::vector<float> h(Largo);
	float x[2][Tramo], y[2][Tramo];
	for(int t = 0; t < Largo / Tramo; ++t)
	{
		for(int k = 0; k < Tramo; ++k)
			x[0][k] = x[1][k] = t == 0 && k == 1 ? .01f : 0.f;
		empezar(c.get(), sr, filtro, hz, resonancia, t == 0);
		filtrar(c.get(), e.get(), filtro, x, y);
		terminar(c.get());
		for(int k = 0; k < Tramo; ++k)
			if(const int n = t * Tramo + k - 1; n >= 0)	// apagándose: el que silba solo queda como un pico alto, no infinito
				h[size_t(n)] = y[0][k] * 100 * std::exp(-float(n) / 600);
	}
	for(int i = 0; i < n; ++i)
	{
		const double w = 2 * 3.14159265358979 * 20 * std::pow(1000., double(i) / (n - 1)) / sr;
		std::complex<double> s = 0, giro = std::polar(1., -w), z = 1;
		for(const float v : h)
		{
			s += double(v) * z;
			z *= giro;
		}
		db[i] = float(20 * std::log10(std::max(std::abs(s), 1e-6)));
	}
}
}
