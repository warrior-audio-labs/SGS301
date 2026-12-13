#include "plugin.hpp"
#include "Waveshaper.hpp"
#include <algorithm>
#include <cmath>

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float sanitizef(float v) { return std::isfinite(v) ? v : 0.f; }

static const char* NOTE_NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

struct SGS301 : Module {
	enum ParamId {
		P_FREQ, P_FINE, P_AUDIO_AMT, P_PITCH_ATTEN,
		TIMBRE_AMT, TIMBRE_ATTEN, SYM_AMT, SYM_OFF, HIGH_AMT, HIGH_OFF, MULT_AMT,
		M_FREQ, M_FINE, M_RANGE, M_WAVE, M_WAVE_ATTEN, M_AUDIO_AMT, M_PITCH_ATTEN,
		MOD_PITCH, MOD_AMP, MOD_TIMBRE, MOD_INDEX_AMT, MOD_INDEX_ATTEN, SYNC_MODE,
		PARAMS_LEN
	};
	enum InputId {
		P_PITCH_CV, P_AUDIO_FM, TIMBRE_CV, SYM_CV, HIGH_CV, MULT_IN,
		M_WAVE_CV, M_PITCH_CV, M_AUDIO_FM, INDEX_CV, SYNC_TRIG,
		INPUTS_LEN
	};
	enum OutputId { P_OUT, M_OUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	float principalPhase = 0.f;
	float modPhase = 0.f;
	bool prevSyncTrig = false;
	float principalDisplaySemi = -24.f; // A2 110 Hz relative to A440
	float trackHzSnapshot = 110.f;
	float modShapeEff = 0.f;

	int intParam(int id, int lo, int hi) {
		return clamp((int)std::round(sanitizef(params[id].getValue())), lo, hi);
	}
	float bipolarParam(int id) { return clampf(sanitizef(params[id].getValue()), -1.f, 1.f); }

	struct PrincipalFreqQuantity : ParamQuantity {
		float baseHz() {
			float v = clampf(sanitizef(getValue()), 0.f, 1.f);
			return 27.f * std::pow(7040.f / 27.f, v);
		}
		float displaySemi() {
			auto* m = dynamic_cast<SGS301*>(module);
			return m ? m->principalDisplaySemi : 12.f * std::log2(baseHz() / 440.f);
		}
		std::string getDisplayValueString() override {
			float semi = sanitizef(displaySemi());
			float midiF = 69.f + semi;
			int nearest = (int)std::floor(midiF + 0.5f);
			int cents = (int)std::round((midiF - (float)nearest) * 100.f);
			int nn = ((nearest % 12) + 12) % 12;
			int oct = (int)std::floor((float)nearest / 12.f) - 1;
			float hz = 440.f * std::pow(2.f, semi / 12.f);
			if (cents == 0)
				return string::f("%s%d %.3g Hz", NOTE_NAMES[nn], oct, (double)hz);
			return string::f("%s%d %+d cents %.3g Hz", NOTE_NAMES[nn], oct, cents, (double)hz);
		}
		float getDisplayValue() override {
			return 440.f * std::pow(2.f, sanitizef(displaySemi()) / 12.f);
		}
		void setDisplayValue(float hz) override {
			float h = clampf(sanitizef(hz), 27.f, 7040.f);
			setValue(clampf(std::log(h / 27.f) / std::log(7040.f / 27.f), 0.f, 1.f));
		}
	};

	struct ModFreqQuantity : ParamQuantity {
		float norm() { return clampf(sanitizef(getValue()), 0.f, 1.f); }
		int range() {
			auto* m = dynamic_cast<SGS301*>(module);
			return m ? m->intParam(M_RANGE, 0, 2) : 0;
		}
		float fineCents() {
			auto* m = dynamic_cast<SGS301*>(module);
			return m ? clampf(sanitizef(m->params[M_FINE].getValue()), -100.f, 100.f) : 0.f;
		}
		float pitchCvSemi() {
			auto* m = dynamic_cast<SGS301*>(module);
			if (!m || !m->inputs[M_PITCH_CV].isConnected())
				return 0.f;
			float att = clampf(sanitizef(m->params[M_PITCH_ATTEN].getValue()), -1.f, 1.f);
			return att * clampf(sanitizef(m->inputs[M_PITCH_CV].getVoltage()), -10.f, 10.f) * 12.f;
		}
		float displayHzOrSemi() {
			float v = norm();
			int r = range();
			if (r == 2)
				return (v - 0.5f) * 48.f + fineCents() / 100.f + pitchCvSemi();
			float hz = (r == 0) ? 0.25f * std::pow(256.f, v) : 27.f * std::pow(7040.f / 27.f, v);
			hz *= std::pow(2.f, fineCents() / 1200.f);
			float semi = 12.f * std::log2(hz / 440.f) + pitchCvSemi();
			return 440.f * std::pow(2.f, semi / 12.f);
		}
		std::string getDisplayValueString() override {
			if (range() == 2) {
				int totalCents = (int)std::round(sanitizef(displayHzOrSemi()) * 100.f);
				int semis = totalCents / 100;
				int cents = totalCents - semis * 100;
				if (cents == 0)
					return string::f("%+d semitones", semis);
				return string::f("%+d semitones %+d cents", semis, cents);
			}
			return string::f("%.3g Hz", (double)displayHzOrSemi());
		}
		float getDisplayValue() override { return displayHzOrSemi(); }
		void setDisplayValue(float v) override {
			if (range() == 2) {
				setValue(clampf(sanitizef(v) / 48.f + 0.5f, 0.f, 1.f));
			} else {
				float hz = clampf(sanitizef(v), range() == 0 ? 0.25f : 27.f, range() == 0 ? 64.f : 7040.f);
				float ratio = (range() == 0) ? (hz / 0.25f) : (hz / 27.f);
				float span = (range() == 0) ? 256.f : (7040.f / 27.f);
				setValue(clampf(std::log(ratio) / std::log(span), 0.f, 1.f));
			}
		}
	};

	struct WaveshapeQuantity : ParamQuantity {
		float eff() {
			auto* m = dynamic_cast<SGS301*>(module);
			return m ? m->modShapeEff : clampf(sanitizef(getValue()), 0.f, 1.f);
		}
		std::string getDisplayValueString() override {
			float s = clampf(sanitizef(eff()), 0.f, 1.f);
			const char* name = (s < 0.25f) ? "Sine" : (s < 0.75f ? "Square" : "Pulse");
			return string::f("%s %d%%", name, (int)std::round(s * 100.f));
		}
		float getDisplayValue() override { return clampf(sanitizef(eff()), 0.f, 1.f); }
		void setDisplayValue(float v) override { setValue(clampf(sanitizef(v), 0.f, 1.f)); }
	};

	SGS301() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam<PrincipalFreqQuantity>(P_FREQ, 0.f, 1.f, 0.2523f, "Principal frequency");
		configParam(P_FINE, -100.f, 100.f, 0.f, "Principal fine tune", " cents");
		configParam(P_AUDIO_AMT, -1.f, 1.f, 0.f, "Principal audio FM amount", "%", -100.f, 100.f);
		configParam(P_PITCH_ATTEN, -1.f, 1.f, 1.f, "Principal pitch CV attenuverter", "%", -100.f, 100.f);

		configParam(TIMBRE_AMT, 0.f, 1.f, 0.f, "Timbre amount", "%", 0.f, 100.f);
		configParam(TIMBRE_ATTEN, -1.f, 1.f, 1.f, "Timbre CV attenuverter", "%", -100.f, 100.f);
		configParam(SYM_AMT, -1.f, 1.f, 0.f, "Symmetry amount", "%", -100.f, 100.f);
		configParam(SYM_OFF, -1.f, 1.f, 0.f, "Symmetry offset", "%", -100.f, 100.f);
		configParam(HIGH_AMT, -1.f, 1.f, 0.f, "High Order amount", "%", -100.f, 100.f);
		configParam(HIGH_OFF, -1.f, 1.f, 0.f, "High Order offset", "%", -100.f, 100.f);
		configParam(MULT_AMT, -1.f, 1.f, 0.f, "Multiplying amount", "%", -100.f, 100.f);

		configParam<ModFreqQuantity>(M_FREQ, 0.f, 1.f, 0.5f, "Modulation frequency");
		configParam(M_FINE, -100.f, 100.f, 0.f, "Modulation fine tune", " cents");
		configSwitch(M_RANGE, 0.f, 2.f, 0.f, "Modulation range", {"Low", "High", "Track"});
		paramQuantities[M_RANGE]->randomizeEnabled = false;
		configParam<WaveshapeQuantity>(M_WAVE, 0.f, 1.f, 0.f, "Modulation waveshape");
		configParam(M_WAVE_ATTEN, -1.f, 1.f, 1.f, "Modulation waveshape CV attenuverter", "%", -100.f, 100.f);
		configParam(M_AUDIO_AMT, -1.f, 1.f, 0.f, "Modulation audio FM amount", "%", -100.f, 100.f);
		configParam(M_PITCH_ATTEN, -1.f, 1.f, 1.f, "Modulation pitch CV attenuverter", "%", -100.f, 100.f);

		configSwitch(MOD_PITCH, 0.f, 1.f, 0.f, "Mod pitch", {"Off", "On"});
		configSwitch(MOD_AMP, 0.f, 1.f, 0.f, "Mod amplitude", {"Off", "On"});
		configSwitch(MOD_TIMBRE, 0.f, 1.f, 0.f, "Mod timbre", {"Off", "On"});
		configSwitch(SYNC_MODE, 0.f, 2.f, 0.f, "Sync mode", {"Off", "Soft", "Hard"});
		configParam(MOD_INDEX_AMT, 0.f, 1.f, 0.f, "Mod index amount", "%", 0.f, 100.f);
		configParam(MOD_INDEX_ATTEN, -1.f, 1.f, 1.f, "Mod index CV attenuverter", "%", -100.f, 100.f);
		paramQuantities[MOD_PITCH]->randomizeEnabled = false;
		paramQuantities[MOD_AMP]->randomizeEnabled = false;
		paramQuantities[MOD_TIMBRE]->randomizeEnabled = false;
		paramQuantities[SYNC_MODE]->randomizeEnabled = false;

		configInput(P_PITCH_CV, "Principal pitch CV input, 1 volt per octave");
		configInput(P_AUDIO_FM, "Principal audio FM input");
		configInput(TIMBRE_CV, "Timbre CV input");
		configInput(SYM_CV, "Symmetry CV input");
		configInput(HIGH_CV, "High Order CV input");
		configInput(MULT_IN, "Multiplying input");
		configInput(M_WAVE_CV, "Modulation waveshape CV input");
		configInput(M_PITCH_CV, "Modulation pitch CV input, 1 volt per octave");
		configInput(M_AUDIO_FM, "Modulation audio FM input");
		configInput(INDEX_CV, "Mod index CV input");
		configInput(SYNC_TRIG, "Sync trigger input");

		configOutput(P_OUT, "Principal output");
		configOutput(M_OUT, "Modulation oscillator output");
	}

	void onReset(const Module::ResetEvent& e) override {
		Module::onReset(e);
		principalPhase = 0.f;
		modPhase = 0.f;
		prevSyncTrig = false;
		principalDisplaySemi = -24.f;
		trackHzSnapshot = 110.f;
		modShapeEff = 0.f;
	}

	void process(const ProcessArgs& args) override {
		float dt = sanitizef(args.sampleTime);
		if (dt < 0.f)
			dt = 0.f;

		// Effective index and waveshape (snapshots for quantities).
		float indexEff = clampf(sanitizef(params[MOD_INDEX_AMT].getValue()) +
			(inputs[INDEX_CV].isConnected() ? bipolarParam(MOD_INDEX_ATTEN) * clampf(sanitizef(inputs[INDEX_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f), 0.f, 1.f);
		float waveCv = inputs[M_WAVE_CV].isConnected() ? clampf(sanitizef(inputs[M_WAVE_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f;
		modShapeEff = clamp01(sanitizef(params[M_WAVE].getValue()) + bipolarParam(M_WAVE_ATTEN) * waveCv);

		float modNormPrev = modWaveform(modPhase, modShapeEff);

		// Principal pitch components.
		float pFreqV = clampf(sanitizef(params[P_FREQ].getValue()), 0.f, 1.f);
		float pBaseSemi = 12.f * std::log2((27.f * std::pow(7040.f / 27.f, pFreqV)) / 440.f);
		float pFineSemi = clampf(sanitizef(params[P_FINE].getValue()), -100.f, 100.f) / 100.f;
		float pPitchSemi = inputs[P_PITCH_CV].isConnected()
			? bipolarParam(P_PITCH_ATTEN) * clampf(sanitizef(inputs[P_PITCH_CV].getVoltage()), -10.f, 10.f) * 12.f : 0.f;
		float pAudioSemi = bipolarParam(P_AUDIO_AMT) * clampf(sanitizef(inputs[P_AUDIO_FM].getVoltage()) / 10.f, -1.f, 1.f) * 24.f;
		principalDisplaySemi = pBaseSemi + pFineSemi + pPitchSemi;
		float internalPitchSemi = (sanitizef(params[MOD_PITCH].getValue()) > 0.5f) ? indexEff * modNormPrev * 12.f : 0.f;
		float pTotalSemi = principalDisplaySemi + pAudioSemi + internalPitchSemi;
		float pFreq = 440.f * std::pow(2.f, pTotalSemi / 12.f);
		if (!std::isfinite(pFreq) || pFreq < 0.f)
			pFreq = 0.f;
		float prevPrincipalPhase = principalPhase;
		principalPhase += pFreq * dt;
		bool principalWrapped = principalPhase >= 1.f;
		principalPhase -= std::floor(principalPhase);

		// Modulation oscillator pitch.
		float mFreqV = clampf(sanitizef(params[M_FREQ].getValue()), 0.f, 1.f);
		float mFineSemi = clampf(sanitizef(params[M_FINE].getValue()), -100.f, 100.f) / 100.f;
		int mRange = intParam(M_RANGE, 0, 2);
		float mSemi;
		if (mRange == 2) {
			mSemi = 12.f * std::log2(trackHzSnapshot / 440.f) + (mFreqV - 0.5f) * 48.f + mFineSemi;
		} else {
			float baseHz = (mRange == 0) ? 0.25f * std::pow(256.f, mFreqV) : 27.f * std::pow(7040.f / 27.f, mFreqV);
			mSemi = 12.f * std::log2(baseHz / 440.f) + mFineSemi;
		}
		if (inputs[M_PITCH_CV].isConnected())
			mSemi += bipolarParam(M_PITCH_ATTEN) * clampf(sanitizef(inputs[M_PITCH_CV].getVoltage()), -10.f, 10.f) * 12.f;
		mSemi += bipolarParam(M_AUDIO_AMT) * clampf(sanitizef(inputs[M_AUDIO_FM].getVoltage()) / 10.f, -1.f, 1.f) * 24.f;
		float mFreq = 440.f * std::pow(2.f, mSemi / 12.f);
		if (!std::isfinite(mFreq) || mFreq < 0.f)
			mFreq = 0.f;

		int syncMode = intParam(SYNC_MODE, 0, 2);
		bool syncTrigGate = sanitizef(inputs[SYNC_TRIG].getVoltage()) >= 1.f;
		bool syncTrigEdge = syncTrigGate && !prevSyncTrig;
		prevSyncTrig = syncTrigGate;

		if (syncMode == 1) { // Soft: pull toward previous principal phase.
			float err = prevPrincipalPhase - modPhase;
			err -= std::floor(err + 0.5f);
			float k = 1.f - std::exp(-dt / 0.02f);
			modPhase += err * k;
			modPhase -= std::floor(modPhase);
		}
		modPhase += mFreq * dt;
		modPhase -= std::floor(modPhase);
		if (syncMode == 2 && (principalWrapped || syncTrigEdge))
			modPhase = 0.f;
		float modNorm = modWaveform(modPhase, modShapeEff);

		// Timbre space effective parameters.
		float mult = 0.f;
		if (inputs[MULT_IN].isConnected())
			mult = clamp11(bipolarParam(MULT_AMT) * clampf(sanitizef(inputs[MULT_IN].getVoltage()) / 10.f, -1.f, 1.f));
		float timbreDrive = clampf(sanitizef(params[TIMBRE_AMT].getValue()) +
			(inputs[TIMBRE_CV].isConnected() ? bipolarParam(TIMBRE_ATTEN) * clampf(sanitizef(inputs[TIMBRE_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f), 0.f, 1.f);
		float symEff = clamp11(sanitizef(params[SYM_AMT].getValue()) + sanitizef(params[SYM_OFF].getValue()) +
			(inputs[SYM_CV].isConnected() ? clampf(sanitizef(inputs[SYM_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f));
		float highEff = clamp11(sanitizef(params[HIGH_AMT].getValue()) + sanitizef(params[HIGH_OFF].getValue()) +
			(inputs[HIGH_CV].isConnected() ? clampf(sanitizef(inputs[HIGH_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f));
		timbreDrive = clamp01(timbreDrive * (1.f + mult));
		symEff = clamp11(symEff * (1.f + mult));
		highEff = clamp11(highEff * (1.f + mult));
		if (sanitizef(params[MOD_TIMBRE].getValue()) > 0.5f)
			timbreDrive = clamp01(timbreDrive + indexEff * modNormPrev);

		float sine = std::sin(2.f * (float)M_PI * principalPhase);
		float x1 = symmetryTransform(sine, symEff);
		float x2 = highOrderTransform(x1, principalPhase, highEff);
		float folded = folderTransform(x2, timbreDrive);
		if (sanitizef(params[MOD_AMP].getValue()) > 0.5f)
			folded *= ((1.f - indexEff) + indexEff * modNorm);
		outputs[P_OUT].setVoltage(clampf(folded * 5.f, -10.f, 10.f));
		outputs[M_OUT].setVoltage(clampf(modNorm * 5.f, -10.f, 10.f));

		trackHzSnapshot = 440.f * std::pow(2.f, principalDisplaySemi / 12.f);
		if (!std::isfinite(trackHzSnapshot) || trackHzSnapshot <= 0.f)
			trackHzSnapshot = 110.f;
	}
};

struct SGS301Widget : ModuleWidget {
	SGS301Widget(SGS301* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/SGS301.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// Panel redesign (2026-12-12, Chunk 9): pitch attenuverters sit
		// immediately after their CV inputs; MULT amount precedes its CV;
		// mod-index trio kept together across the row wrap. Creation = panel.
		auto LP = [](int slot) { return Vec(35.f + (float)(slot % 3) * 70.f, 48.f + (float)(slot / 3) * 52.f); };
		auto RP = [](int slot) { return Vec(245.f + (float)(slot % 3) * 70.f, 48.f + (float)(slot / 3) * 52.f); };
		int L = 0, R = 0;
		// Left half: Principal, Timbre, Symmetry/High Order, Mult
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::P_FREQ));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::P_FINE));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS301::P_PITCH_CV));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::P_PITCH_ATTEN));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS301::P_AUDIO_FM));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::P_AUDIO_AMT));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::TIMBRE_AMT));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS301::TIMBRE_CV));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::TIMBRE_ATTEN));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::SYM_AMT));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::SYM_OFF));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS301::SYM_CV));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::HIGH_AMT));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::HIGH_OFF));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS301::HIGH_CV));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS301::MULT_AMT));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS301::MULT_IN));
		// Right half: Modulation oscillator, then Internal/Sync
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::M_FREQ));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::M_FINE));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS301::M_RANGE));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::M_WAVE));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS301::M_WAVE_CV));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::M_WAVE_ATTEN));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS301::M_PITCH_CV));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::M_PITCH_ATTEN));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS301::M_AUDIO_FM));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::M_AUDIO_AMT));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS301::MOD_PITCH));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS301::MOD_AMP));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS301::MOD_TIMBRE));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::MOD_INDEX_AMT));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS301::INDEX_CV));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS301::MOD_INDEX_ATTEN));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS301::SYNC_MODE));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS301::SYNC_TRIG));

		addOutput(createOutputCentered<PJ301MPort>(Vec(105.f, 352.f), module, SGS301::P_OUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(315.f, 352.f), module, SGS301::M_OUT));
	}
};

Model* modelSGS301 = createModel<SGS301, SGS301Widget>("SGS301");
