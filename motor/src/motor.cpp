#include "motor.h"

#include <algorithm>
#include <cmath>

Motor::Motor(double sr)
{
	preparar(sr);
}

void Motor::preparar(double sr)
{
	m_tablas = Lado::frecuencia(sr);
	m_sr = sr;
	m_comun.preparar(sr);
	m_tecla = -1;
	m_cuantas = 0;
	m_pedal = m_debe = false;
	m_paso = float(1 - std::exp(-1 / (.005 * sr)));	// 5 ms para llegar, sin ruido al mover una perilla
	m_pasoBase = float(1 - std::exp(-Lado::Bloque / (.03 * sr)));	// lo que tardan esos efectos en seguir a su perilla
	m_pasoMezcla = float(1 - std::exp(-Lado::Bloque / (.005 * sr)));
	m_pasoGrave = float(1 - std::exp(-2 * 3.14159265358979 * 10 / sr));
	m_pos = Lado::Bloque;
	m_cadena.preparar(sr);
	m_salG = m_salMeta;
	enlazar();
	for(int i = 0; i < 2; ++i)
	{
		ajustar(i, m_c[i].a);
		m_c[i].lado.reiniciar();
		m_c[i].grave = 0;
		for(int k = 0; k < 2; ++k)
			m_c[i].g[k] = m_c[i].meta[k];
	}
}

void Motor::ajustar(int lado, const AjusteLado& a)
{
	auto& c = m_c[lado];
	if(!a.on && c.a.on)
	{
		Lado::usar(m_tablas);
		c.lado.soltarTodo();
	}
	if(a.mono != c.a.mono)
	{
		Lado::usar(m_tablas);
		c.lado.mono(a.mono);
	}
	c.a = a;
	c.lado.glide(a.glide, m_sr);
	c.lado.afinacion(a.cents);
	c.lado.transpose(a.transpose);

	mezcla(lado, a.vol, a.pan, a.on);
}

// Potencia constante: el lado suena igual de fuerte en cualquier posición
void Motor::mezcla(int lado, float volumen, float pan, float prendido)
{
	auto& c = m_c[lado];
	const float angulo = (pan + 1) * .785398163f, vol = prendido * volumen * volumen;
	c.meta[0] = pan >= 1 ? 0 : vol * std::cos(angulo);
	c.meta[1] = pan <= -1 ? 0 : vol * std::sin(angulo);
}

void Motor::tempo(double bpm, double compas, double posicion, bool toca)
{
	m_cadena.tempo(bpm, compas);
	m_reloj.bpm = std::isfinite(bpm) && bpm > 1 ? std::min(bpm, 999.) : 120;
	m_reloj.compas = std::isfinite(compas) && compas > 0 ? std::min(compas, 32.) : 4;
	m_reloj.toca = toca && std::isfinite(posicion);
	if(m_reloj.toca)
		m_reloj.posicion = posicion;
}

void Motor::modulacion(const mod::Mapa& m)
{
	Lado::usar(m_tablas);
	m_comun.poner(m);
	enlazar();
}

void Motor::enlazar()
{
	for(int i = 0; i < 2; ++i)
	{
		m_c[i].lado.modular(m_comun.voz[i].n ? &m_comun : nullptr, i);
		mezcla(i, m_c[i].a.vol, m_c[i].a.pan, m_c[i].a.on);	// lo que ya no se mueve vuelve a su perilla
	}
	for(int i = 0; i < fx::Lugares; ++i)
		m_cadena.ajustar(i, m_fx[i]);
}

// Sólo si es lo primero por lo que pasa ese lado: después de otro efecto las notas ya están juntas.
// Y si lo mueve algo que puede ser distinto en cada una; si no, con uno alcanza.
int Motor::filtroDeNotas(const int lado) const
{
	for(int i = 0; i < fx::Lugares; ++i)
	{
		const auto& a = m_fx[i];
		if(a.tipo == fx::Vacio || !a.on || !fx::ficha(a.tipo).hecho || a.de == (lado ? fx::SoloA : fx::SoloB))
			continue;
		if(a.tipo != fx::Filter)
			return -1;
		const auto& l = m_comun.efectos;
		for(int k = 0; k < l.n; ++k)
		{
			const auto& c = l.a[size_t(k)];
			const int cual = l.cual[size_t(c.grupo)];
			const auto& f = fx::ficha(fx::Filter).p[size_t(cual % fx::Perillas)];
			if(cual / fx::Perillas == i && f.rotulo && !f.opciones && m_comun.porNota(c.c.s))
				return i;
		}
		return -1;
	}
	return -1;
}

void Motor::mover()
{
	const int porNota[2] = {filtroDeNotas(0), filtroDeNotas(1)};
	FiltroNotas filtro[2];
	float suma[mod::Activas];
	const auto& ultima = m_comun.ultima;
	const auto& deMezcla = m_comun.mezcla;
	for(int i = 0; i < 2; ++i)
	{
		auto& c = m_c[i];
		c.directo = false;
		for(int g = 0; deMezcla.n && g < deMezcla.grupos; ++g)
			c.directo |= deMezcla.cual[size_t(g)] / 2 == i;
		const auto llega = [&](float& x, const float a) { x = !c.directo || std::abs(a - x) < 1e-4f ? a : x + (a - x) * m_pasoMezcla; };
		llega(c.vol, c.a.vol); llega(c.pan, c.a.pan); llega(c.prendido, c.a.on);
	}
	if(const auto& l = deMezcla; l.n)
	{
		l.sumar(ultima, suma);
		float v[4] = {m_c[0].pan, m_c[0].vol, m_c[1].pan, m_c[1].vol};
		for(int g = 0; g < l.grupos; ++g)
		{
			const int k = l.cual[size_t(g)];
			const bool pan = k % 2 == mod::Pan;
			v[k] = std::clamp(v[k] + suma[g] * (pan ? 2 : 1), pan ? -1.f : 0.f, 1.f);
			m_comun.vivo(l, g, pan ? v[k] / 2 + .5f : v[k]);
		}
		for(int i = 0; i < 2; ++i)
			mezcla(i, v[i * 2 + mod::Vol], v[i * 2 + mod::Pan], m_c[i].prendido);
	}
	if(const auto& l = m_comun.efectos; l.n)
	{
		l.sumar(ultima, suma);
		fx::Ajuste a[fx::Lugares];
		std::copy(m_fx, m_fx + fx::Lugares, a);
		bool mueve[fx::Lugares] = {};
		for(int g = 0; g < l.grupos; ++g)
			mueve[l.cual[size_t(g)] / fx::Perillas] = true;
		// Los efectos siguen a la modulación sin glide, menos el Delay, que es como una cinta. Lo que se suaviza es la perilla, para que moverla a mano siga igual.
		for(int i = 0; i < fx::Lugares; ++i)
		{
			auto& b = m_base[i];
			const int t = a[i].tipo;
			mueve[i] &= t != fx::Delay;
			if(!mueve[i] || b.tipo != t)
			{
				b = a[i];
				b.tipo = mueve[i] ? t : fx::Vacio;
			}
			if(!mueve[i])
				continue;
			for(size_t k = 0; k < fx::Perillas; ++k)
			{
				const float falta = a[i].p[k] - b.p[k];
				b.p[k] = fx::ficha(t).p[k].opciones || std::abs(falta) < .01f ? a[i].p[k] : b.p[k] + falta * m_pasoBase;
			}
			a[i].p = b.p;
			a[i].directo = true;
			for(int s = 0; s < 2; ++s)
				if(porNota[s] == i)
					filtro[s] = {true, i, fx::opcion(b.p[2], fx::ficha(fx::Filter).p[2].opciones), b.p};
		}
		for(int g = 0; g < l.grupos; ++g)
		{
			const int i = l.cual[size_t(g)] / fx::Perillas, k = l.cual[size_t(g)] % fx::Perillas;
			const auto& f = fx::ficha(a[i].tipo).p[size_t(k)];
			if(!f.rotulo || f.opciones)
				continue;
			if(k == 0 && a[i].sync && fx::ficha(a[i].tipo).conTempo)	// con Tempo sync mueve la división, a saltos
			{
				a[i].div = fx::divisionEn(a[i].tipo, fx::lugarDivision(a[i].tipo, a[i].div) + suma[g]);
				m_comun.vivo(l, g, fx::lugarDivision(a[i].tipo, a[i].div));
				continue;
			}
			float& v = a[i].p[size_t(k)];
			v = std::clamp(v + suma[g] * 100, 0.f, 100.f);
			m_comun.vivo(l, g, v / 100);
		}
		for(int i = 0; i < fx::Lugares; ++i)
			m_cadena.ajustar(i, a[i]);
	}
	for(int s = 0; s < 2; ++s)
	{
		m_c[s].lado.filtrar(filtro[s], &m_comun);
		m_porNota[s].store(porNota[s], std::memory_order_relaxed);
	}
}

void Motor::soltarUltima()
{
	m_comun.ultima.soltar();
	m_tecla = -1;
	m_debe = false;
}

void Motor::modo(bool split, int corte)
{
	m_split = split;
	m_corte = corte;
}

void Motor::ponerVoz(int lado, const Voz& v)
{
	Lado::usar(m_tablas);
	m_c[lado].lado.ponerVoz(v);
}

void Motor::cambiarVoz(int lado, const Voz& v)
{
	Lado::usar(m_tablas);
	m_c[lado].lado.cambiarVoz(v);
}

void Motor::editarVoz(int lado, const Voz& v)
{
	Lado::usar(m_tablas);
	m_c[lado].lado.editarVoz(v);
}

void Motor::soltarTodo()
{
	Lado::usar(m_tablas);
	for(auto& c : m_c)
		c.lado.soltarTodo();
	m_cuantas = 0;
	m_comun.presion(0);	// sin teclas apretadas no hay presión
	soltarUltima();
}

int Motor::apretada(const int tecla) const
{
	for(int i = 0; i < m_cuantas; ++i)
		if(m_apretadas[size_t(i)].tecla == tecla)
			return i;
	return -1;
}

// La última nota mueve lo que es uno para todas: la mezcla y los efectos. Si en Mono la nota nueva sigue a la
// que suena, sus envolventes y sus LFO también siguen.
void Motor::apretar(const int tecla, const int fuerza, const int lados, const float azar)
{
	bool liga = m_tecla >= 0;
	for(int i = 0; i < 2; ++i)
		liga &= !(lados >> i & 1) || m_c[i].lado.liga(m_tecla);
	if(const int k = apretada(tecla); k >= 0)	// la misma, sin haberla soltado
		std::copy(m_apretadas.begin() + k + 1, m_apretadas.begin() + m_cuantas--, m_apretadas.begin() + k);
	m_apretadas[size_t(m_cuantas++)] = {uint8_t(tecla), uint8_t(lados)};
	if(liga)
		m_comun.ultima.tecla(tecla);
	else
		m_comun.ultima.empezar(tecla, fuerza, azar);
	m_tecla = tecla;
	m_debe = false;
}

// Al soltar la última, si queda otra apretada en el mismo lado, se sigue con ésa: todavía suena
void Motor::soltar(const int tecla)
{
	const int k = apretada(tecla);
	if(k < 0)
		return;
	const int lados = m_apretadas[size_t(k)].lados;
	std::copy(m_apretadas.begin() + k + 1, m_apretadas.begin() + m_cuantas--, m_apretadas.begin() + k);
	if(tecla != m_tecla)
		return;
	for(int i = m_cuantas - 1; i >= 0; --i)
		if(m_apretadas[size_t(i)].lados & lados)
		{
			m_tecla = m_apretadas[size_t(i)].tecla;
			bool mono = true;	// ahí la nota vuelve a esa tecla; si no, la que sigue sonando es otra
			for(int l = 0; l < 2; ++l)
				mono &= !(lados >> l & 1) || m_c[l].lado.liga(tecla);
			if(mono)
				m_comun.ultima.tecla(m_tecla);
			return;
		}
	if(m_pedal) m_debe = true;
	else soltarUltima();
}

void Motor::evento(const uint8_t* d)
{
	const int tipo = d[0] & 0xf0, x = d[1] & 127, y = d[2] & 127;
	if(tipo == 0xb0 && x == 120)
		m_cadena.callar();
	const auto toca = [&](int i) { return m_c[i].a.on && (!m_split || (x < m_corte) == (i == 0)); };
	float azar = 0;
	if(tipo == 0x90 && y)
	{
		if(toca(0) || toca(1))	// la misma nota tiene el mismo azar en los dos lados
		{
			azar = m_comun.dado();
			apretar(x, y, int(toca(0)) | int(toca(1)) << 1, azar);
		}
	}
	else if(tipo == 0x80 || tipo == 0x90)
		soltar(x);
	else if(tipo == 0xb0 && (x == 64 || x == 121))
	{
		m_pedal = x == 64 && y >= 64;
		if(!m_pedal && m_debe) soltarUltima();
	}
	else if(tipo == 0xb0 && (x == 120 || x == 123))
	{
		m_pedal = false;
		m_cuantas = 0;
		m_comun.presion(0);
		soltarUltima();
	}
	if(tipo == 0xb0 && (x == 1 || x == 121))
		m_comun.rueda(x == 1 ? y : 0);	// no agrega vibrato, como en un DX7: sólo mueve lo que se le asigna
	if(tipo == 0xd0 || (tipo == 0xb0 && x == 121))
		m_comun.presion(tipo == 0xd0 ? x : 0);
	for(int i = 0; i < 2; ++i)
	{
		auto& l = m_c[i].lado;
		if(tipo == 0x90 && y)
		{
			if(toca(i))
				l.notaOn(x, y, azar);
		}
		else if(tipo == 0x80 || tipo == 0x90)
			l.notaOff(x);	// a los dos: el modo pudo cambiar con la tecla apretada
		else if(tipo == 0xe0)
			l.bend(x | y << 7);
		else if(tipo == 0xb0)
		{
			switch(x)
			{
			case 64: l.pedal(y >= 64); break;
			case 120: l.callar(); break;
			case 121: l.bend(0x2000); l.pedal(false); break;
			case 123: l.soltarTodo(); break;
			}
		}
	}
}

void Motor::bloque()
{
	if(m_comun.avanzar(m_reloj))
		enlazar();
	m_reloj.posicion += Lado::Bloque * m_reloj.bpm / 60 / m_sr;
	mover();
	fx::Estereo s[2];
	fx::Cadena::YaFiltrado ya[2];
	for(int i = 0; i < 2; ++i)
	{
		auto& c = m_c[i];
		float g[2][Lado::Bloque], junta[Lado::Bloque], filtrado[Lado::Bloque], cuanto[Lado::Bloque];
		const float paso[2] = {(c.meta[0] - c.g[0]) / Lado::Bloque, (c.meta[1] - c.g[1]) / Lado::Bloque};
		if(c.g[0] == c.meta[0] && c.g[1] == c.meta[1])	// las perillas quietas: casi siempre
		{
			for(int k = 0; k < 2; ++k)
				std::fill_n(g[k], Lado::Bloque, c.g[k]);
			std::fill_n(junta, Lado::Bloque, std::sqrt((c.g[0] * c.g[0] + c.g[1] * c.g[1]) / 2));
		}
		else for(int n = 0; n < Lado::Bloque; ++n)
		{
			for(int k = 0; k < 2; ++k)
			{
				if(c.directo)	// en línea recta durante el tramo, para que un LFO rápido llegue entero
				{
					g[k][n] = c.g[k] = n == Lado::Bloque - 1 ? c.meta[k] : c.g[k] + paso[k];
					continue;
				}
				const float falta = c.meta[k] - c.g[k];
				g[k][n] = c.g[k] = std::abs(falta) < 1e-5f ? c.meta[k] : c.g[k] + falta * m_paso;
			}
			junta[n] = std::sqrt((g[0][n] * g[0][n] + g[1][n] * g[1][n]) / 2);	// los filtros de las notas son mono: el paneo va después
		}
		if(c.lado.bloque(c.buf, junta, filtrado, cuanto))
			ya[i].lugar = c.lado.lugarFiltro();
		if(ya[i].lugar < 0 && c.grave == 0 && std::all_of(c.buf, c.buf + Lado::Bloque, [](float x) { return x == 0; }))	// callado
		{
			for(int k = 0; k < 2; ++k)
			{
				std::fill_n(s[i][k], Lado::Bloque, 0.f);
				for(int n = Lado::Bloque; n--;)
					if(junta[n] > 1e-4f)
					{
						c.reparte[k] = g[k][n] / junta[n];
						break;
					}
			}
			continue;
		}
		// Dos operadores casi afinados igual dan una onda tan lenta que no se oye, pero gasta volumen y corre al Drive.
		// Dexed también la saca, pero después del código que usamos (PluginFx).
		for(float& x : c.buf)
		{
			c.grave += m_pasoGrave * (x - c.grave);
			x -= c.grave;
		}
		if(std::abs(c.grave) < 1e-9f)
			c.grave = 0;
		for(int k = 0; k < 2; ++k)
			for(int n = 0; n < Lado::Bloque; ++n)
			{
				s[i][k][n] = c.buf[n] * g[k][n];
				if(junta[n] > 1e-4f)	// en silencio queda el último paneo, para lo que el filtro siga sonando
					c.reparte[k] = g[k][n] / junta[n];
				if(ya[i].lugar >= 0)	// lo que ya viene filtrado no pasa por el Filter de todas
				{
					ya[i].x[k][n] = filtrado[n] * c.reparte[k] * cuanto[n];
					s[i][k][n] *= 1 - cuanto[n];
				}
			}
	}
	m_cadena.procesar(s[0], s[1], m_sal, ya);
	if(m_salG == 1 && m_salMeta == 1)
		return;
	for(int n = 0; n < Lado::Bloque; ++n)
	{
		const float falta = m_salMeta - m_salG;
		m_salG = std::abs(falta) < 1e-5f ? m_salMeta : m_salG + falta * m_paso;
		m_sal[0][n] *= m_salG;
		m_sal[1][n] *= m_salG;
	}
}

void Motor::procesar(float* izq, float* der, int muestras, const Evento* e, int cantidad)
{
	Lado::usar(m_tablas);
	const Evento* fin = e + cantidad;
	for(int i = 0; i < muestras; ++i)
	{
		if(m_pos == Lado::Bloque)
		{
			// Los eventos entran al empezar cada tramo de 64, sin importar el bloque del DAW
			for(; e != fin && e->muestra <= i; ++e)
				evento(e->d);
			bloque();
			m_pos = 0;
		}
		izq[i] = m_sal[0][m_pos];
		der[i] = m_sal[1][m_pos];
		++m_pos;
	}
	for(; e != fin; ++e)
		evento(e->d);
}
