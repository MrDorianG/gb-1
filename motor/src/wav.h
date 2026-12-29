#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// Estéreo de 16 bits
inline bool guardarWav(const std::string& ruta, const std::vector<float>& izq, const std::vector<float>& der, int sr)
{
	std::vector<int16_t> d;
	for(size_t i = 0; i < izq.size(); ++i)
		for(float x : {izq[i], der[i]})
			d.push_back(int16_t(std::lround(std::clamp(x, -1.f, 1.f) * 32767)));
	FILE* f = std::fopen(ruta.c_str(), "wb");
	if(!f)
		return false;
	const uint32_t datos = uint32_t(d.size() * 2), total = datos + 36, largo = 16, formato = 1 | 2 << 16, porSegundo = sr * 4, cuadro = 4 | 16 << 16, r = sr;
	std::fwrite("RIFF", 1, 4, f); std::fwrite(&total, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
	for(uint32_t x : {largo, formato, r, porSegundo, cuadro}) std::fwrite(&x, 4, 1, f);
	std::fwrite("data", 1, 4, f); std::fwrite(&datos, 4, 1, f);
	const bool bien = std::fwrite(d.data(), 2, d.size(), f) == d.size();
	return std::fclose(f) == 0 && bien;
}
