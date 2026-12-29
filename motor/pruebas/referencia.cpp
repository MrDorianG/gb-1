// El código original de Dexed 1.1.1 (GPL v3), desde referencia/ y sin cambios.
// El reparto de voces y la lectura de voces están copiados de PluginProcessor.cpp y Cartridge.cpp,
// sin JUCE, modo mono, portamento ni MPE.
#include "guion.h"
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

#include "engine/EngineMkI.h"
#include "msfa/dx7note.h"
#include "msfa/exp2.h"
#include "msfa/freqlut.h"
#include "msfa/lfo.h"
#include "msfa/sin.h"

struct StandardTuning : TuningState
{
	int32_t midinote_to_logfreq(int n) override { return 50857777 + (1 << 24) / 12 * n; }
};

// Dexed no inicia todas sus variables: acá arrancan en cero
template<class T, class... A> T* enCero(A&&... a)
{
	void* p = std::calloc(1, sizeof(T));
	return new(p) T(a...);
}

#define MAX_ACTIVE_NOTES 16
struct ProcessorVoice { int midi_note; int velocity; int keydown_seq; bool keydown, sustained, live; Dx7Note* dx7_note; };

struct Dexed
{
	std::shared_ptr<TuningState> synthTuningState = std::make_shared<StandardTuning>();
	ProcessorVoice voices[MAX_ACTIVE_NOTES];
	uint8_t activeProgram[161] = {};
	Lfo& lfo = *enCero<Lfo>();
	Controllers controllers;
	EngineMkI engine;
	int currentNote = 0, nextKeydownSeq = 0;
	bool sustain = false;

	explicit Dexed(const uint8_t* program)
	{
		memcpy(activeProgram, program, 156);
		for(auto& v : voices) v = {-1, 0, -1, false, false, false, enCero<Dx7Note>(synthTuningState, (MTSClient*)nullptr)};
		controllers.core = &engine;
		controllers.mpeEnabled = false;
		controllers.pitch_range_up = controllers.pitch_range_dn = 2;
		controllers.pitch_step = 0;
		controllers.masterTune = 0;
		controllers.pitch_cc = 0x2000;
		controllers.modwheel_cc = controllers.foot_cc = controllers.breath_cc = controllers.aftertouch_cc = 0;
		controllers.portamento_enable_cc = controllers.portamento_gliss_cc = false;
		controllers.portamento_cc = 0;
		controllers.wheel.range = 50;
		controllers.wheel.pitch = true;
		controllers.refresh();
		lfo.reset(activeProgram + 137);
	}
	void notaOn(uint8_t pitch, uint8_t velo)
	{
		pitch += activeProgram[144] - 24;
		bool triggerLfo = true;
		int bestNote = currentNote, bestScore = -1, note = currentNote;
		for (int i = 0; i < MAX_ACTIVE_NOTES; i++) {
			const ProcessorVoice &v = voices[note];
			if ( v.keydown ) triggerLfo = false;
			int score = 0;
			if ( !v.dx7_note->isPlaying() ) score += 4;
			if ( !v.keydown )               score += 2;
			if (  v.midi_note == pitch )    score += 1;
			if ( score > bestScore || (score == bestScore && v.keydown_seq < voices[bestNote].keydown_seq) ) {
				bestNote  = note;
				bestScore = score;
			}
			note = (note + 1) % MAX_ACTIVE_NOTES;
		}
		if ( triggerLfo ) lfo.keydown();
		note = bestNote;
		currentNote = (note + 1) % MAX_ACTIVE_NOTES;
		voices[note].midi_note = pitch;
		voices[note].velocity = velo;
		voices[note].sustained = sustain;
		voices[note].keydown = true;
		voices[note].keydown_seq = nextKeydownSeq++;
		bool voice_steal = voices[note].dx7_note->isPlaying();
		voices[note].dx7_note->init(activeProgram, pitch, velo, 1, &controllers);
		if ( activeProgram[136] && !voice_steal ) voices[note].dx7_note->oscSync();
		if ( !activeProgram[136] ) {
			for(int i=0; i<MAX_ACTIVE_NOTES; i++) {
				if ( i != note && voices[i].dx7_note->isPlaying() && voices[i].midi_note == pitch ) {
					voices[note].dx7_note->transferPhase(*voices[i].dx7_note);
					break;
				}
			}
		}
		voices[note].live = true;
	}
	void notaOff(uint8_t pitch)
	{
		pitch += activeProgram[144] - 24;
		int note;
		for (note=0; note<MAX_ACTIVE_NOTES; ++note) {
			if ( voices[note].midi_note == pitch && voices[note].keydown ) {
				voices[note].keydown = false;
				break;
			}
		}
		if ( note >= MAX_ACTIVE_NOTES ) return;
		if ( sustain ) voices[note].sustained = true;
		else voices[note].dx7_note->keyup();
	}
	void pedal(bool s)
	{
		sustain = s;
		if (!sustain) {
			for (int note = 0; note < MAX_ACTIVE_NOTES; note++) {
				if (voices[note].sustained && !voices[note].keydown) {
					voices[note].dx7_note->keyup();
					voices[note].sustained = false;
				}
			}
		}
	}
	void rueda(int v) { controllers.modwheel_cc = v; controllers.refresh(); }
	void bend(int v) { controllers.pitch_cc = v; }
	void bloque(float* sumbuf)
	{
		AlignedBuf<int32_t, N> audiobuf;
		for (int j = 0; j < N; ++j) { audiobuf.get()[j] = 0; sumbuf[j] = 0; }
		int32_t lfovalue = lfo.getsample();
		int32_t lfodelay = lfo.getdelay();
		for (int note = 0; note < MAX_ACTIVE_NOTES; ++note) {
			if (!voices[note].live) continue;
			voices[note].dx7_note->compute(audiobuf.get(), lfovalue, lfodelay, &controllers);
			for (int j=0; j < N; ++j) {
				int32_t val = audiobuf.get()[j];
				val = val >> 4;
				int clip_val = val < -(1 << 24) ? 0x8000 : val >= (1 << 24) ? 0x7fff : val >> 9;
				float f = ((float) clip_val) / (float) 0x8000;
				if( f > 1 ) f = 1;
				if( f < -1 ) f = -1;
				sumbuf[j] += f;
				audiobuf.get()[j] = 0;
			}
		}
	}
};

static uint8_t normparm(uint8_t value, char max) { return value <= max ? value : uint8_t(((float)value)/255 * max); }

static void unpackProgram(const uint8_t* bulk, uint8_t* ret)
{
	for (int op = 0; op < 6; op++) {
		for (int i = 0; i < 11; i++) ret[op * 21 + i] = normparm(bulk[op * 17 + i] & 0x7F, 99);
		char leftrightcurves = bulk[op * 17 + 11]&0xF;
		ret[op * 21 + 11] = leftrightcurves & 3;
		ret[op * 21 + 12] = (leftrightcurves >> 2) & 3;
		char detune_rs = bulk[op * 17 + 12]&0x7F;
		ret[op * 21 + 13] = detune_rs & 7;
		char kvs_ams = bulk[op * 17 + 13]&0x1F;
		ret[op * 21 + 14] = kvs_ams & 3;
		ret[op * 21 + 15] = (kvs_ams >> 2) & 7;
		ret[op * 21 + 16] = bulk[op * 17 + 14]&0x7F;
		char fcoarse_mode = bulk[op * 17 + 15]&0x3F;
		ret[op * 21 + 17] = fcoarse_mode & 1;
		ret[op * 21 + 18] = (fcoarse_mode >> 1)&0x1F;
		ret[op * 21 + 19] = bulk[op * 17 + 16]&0x7F;
		ret[op * 21 + 20] = (detune_rs >> 3) &0x7F;
	}
	for (int i = 0; i < 8; i++) ret[126+i] = normparm(bulk[102+i] & 0x7F, 99);
	ret[134] = bulk[110]&0x1F;
	ret[135] = bulk[111] & 7; ret[136] = (bulk[111]&0xF) >> 3;
	for (int i = 0; i < 4; i++) ret[137+i] = bulk[112+i] & 0x7F;
	char l = bulk[116] & 0x7F;
	ret[141] = l & 1; ret[142] = (l >> 1) & 7; ret[143] = l >> 4;
	ret[144] = bulk[117] & 0x7F;
	ret[155] = 63;
}

int main(int, char** a)
{
	const auto d = leerArchivo(a[1]);
	if(d.size() < 4104) return 1;
	Exp2::init(); Tanh::init(); Sin::init();
	std::vector<float> sale;
	for(double sr : {44100., 96000.})
	{
		Freqlut::init(sr); Lfo::init(sr); PitchEnv::init(sr); Env::init_sr(sr); Porta::init_sr(sr);
		for(int i = 0; i < 32; ++i)
		{
			uint8_t p[161] = {};
			unpackProgram(d.data() + 6 + i * 128, p);
			igualarFeedback(p, false);
			dosVueltas(p, [&](bool entero) {
				Dexed x(p);
				tocarGuion(x, sale, entero);
			});
		}
	}
	return guardarMuestras(a[2], sale);
}
