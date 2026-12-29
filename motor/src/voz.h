#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Una voz de DX7 desarmada: 6 operadores de 21 bytes (del 6 al 1), 19 valores
// comunes, el nombre y qué operadores están prendidos
struct Voz
{
	std::array<uint8_t, 156> p;

	Voz();	// la voz inicial del DX7: un seno
	std::string nombre() const;
	bool operator==(const Voz&) const = default;
};

using Banco = std::array<Voz, 32>;

// Cómo se conectan los operadores, del 6 al 1, en el formato de msfa. Para dibujarlo.
std::array<uint8_t, 6> conexiones(int algoritmo);	// 0 a 31

// Deja todos los valores en el rango del DX7. El motor usa algunos como índice de tabla.
void sanear(Voz&);

// El mayor valor de cada control en el panel, y si lo puede mover la modulación: no, los que eligen de una lista
int tope(int byte);
bool modulable(int byte);

// Lee un .syx de 32 voces, o sus 4096 bytes sin encabezado
std::optional<Banco> leerBanco(const uint8_t* datos, size_t largo);
bool soloUnBanco(const uint8_t* datos, size_t largo);	// si no tiene nada más: reescribirlo con escribirBanco no pierde nada

// Un cartucho de 32 voces, como los del DX7: 4104 bytes con encabezado y suma de control
std::vector<uint8_t> escribirBanco(const Banco&);

// Una voz sola, en el .syx de una voz del DX7, y el mensaje que dice qué operadores están prendidos
std::vector<uint8_t> escribirVoz(const Voz&);
std::optional<Voz> leerVoz(const uint8_t* datos, size_t largo);
