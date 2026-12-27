#include "plugin.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <random>
#include <string>

// Standard module-menu shortcut fallback for keyboard/RackAccess users.
// RackAccess normally handles Command+Enter (Control+Enter on macOS); if its
// key hook is inactive or throws while building a menu, Rack's own key
// dispatch reaches the module widget and opens the same context menu.
static bool warriorIsModuleMenuKey(int key, int mods, int action) {
	if (action != GLFW_PRESS || (key != GLFW_KEY_ENTER && key != GLFW_KEY_KP_ENTER))
		return false;
	int m = mods & RACK_MOD_MASK;
	if (m == RACK_MOD_CTRL)
		return true;
#if defined ARCH_MAC
	if (m == GLFW_MOD_CONTROL)
		return true;
#endif
	return false;
}


// Tropic Transform D (Warrior Audio Labs): real-time drum-gate
// stream processor. Eight generic parts, each transforming its
// incoming gate stream live (Echo/Thin/Ratchet/Flam/Roll/
// Euclidean) with generative variation, a bar-counted
// transform timeline, optional Timeline Sync and Transform
// Probability. No pattern storage, no clock input: incoming
// gates are the steps. Original suite design (owner-locked).

static float ttdSan(float v) { return std::isfinite(v) ? v : 0.f; }
static float ttdClamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
static int ttdClampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float ttdClampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static bool ttdParseFloat(const std::string& s, float* out) {
	const char* c = s.c_str();
	while (*c && !((*c >= '0' && *c <= '9') || *c == '-' || *c == '+')) c++;
	if (!*c) return false;
	char* end = nullptr;
	float v = std::strtof(c, &end);
	if (end == c || !std::isfinite(v)) return false;
	*out = v;
	return true;
}
static const char* const TTD_TRANSFORM_NAMES[7] = {
	"Off", "Echo", "Thin", "Ratchet", "Flam", "Roll", "Euclidean"};
static const char* const TTD_EXPIRY_NAMES[6] = {
	"Stay", "Next", "Random", "Cycle", "Bypass", "Specific"};

enum PoolField {
	TTD_NONE = -1, TTD_REPEATS, TTD_DECAY, TTD_VARREP, TTD_DENSITY,
	TTD_OFFSETMS, TTD_RATEHZ, TTD_STEPS, TTD_HITS, TTD_ROTATE, TTD_VARHITS,
	TTD_AMOUNT, TTD_CHOE, TTD_GATEWIDTH, TTD_ACCDECAY,
	TTD_DURBARS, TTD_EXPIRY, TTD_TARGET, TTD_TRANSSEL
};

struct TTDPoolKnobQuantity : ParamQuantity {
	int slot = 1;
	std::string getLabel() override;
	std::string getDisplayValueString() override;
};
struct TTDPoolSelectQuantity : ParamQuantity {
	int slot = 1;
	std::string getLabel() override;
	std::string getDisplayValueString() override;
	void setDisplayValueString(std::string s) override;
};
struct TTDPoolSwitchQuantity : ParamQuantity {
	std::string getLabel() override;
	std::string getDisplayValueString() override;
	void setDisplayValueString(std::string s) override;
};
struct TTDStatusQuantity : ParamQuantity {
	std::string getDisplayValueString() override;
	float getDisplayValue() override { return 0.f; }
	void setDisplayValue(float v) override { (void) v; }
};

struct TropicTransformD : Module {
	enum ParamId {
		BYPASS_SWITCH_PARAM, GLOBAL_AMOUNT_KNOB_PARAM, TRANSFORM_TRIGGER_PARAM,
		PROB_ENABLE_SWITCH_PARAM, SYNC_MODE_SELECTOR_PARAM, STATUS_PARAM,
		PART_SELECTOR_PARAM, SECTION_SELECTOR_PARAM,
		EDITOR_SELECT_1_PARAM, EDITOR_SELECT_2_PARAM, EDITOR_SELECT_3_PARAM,
		EDITOR_SWITCH_1_PARAM,
		EDITOR_KNOB_1_PARAM, EDITOR_KNOB_2_PARAM, EDITOR_KNOB_3_PARAM, EDITOR_KNOB_4_PARAM,
		EDITOR_KNOB_5_PARAM, EDITOR_KNOB_6_PARAM, EDITOR_KNOB_7_PARAM,
		MUTE_1_PARAM, MUTE_2_PARAM, MUTE_3_PARAM, MUTE_4_PARAM,
		MUTE_5_PARAM, MUTE_6_PARAM, MUTE_7_PARAM, MUTE_8_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		PART1_GATE_INPUT, PART2_GATE_INPUT, PART3_GATE_INPUT, PART4_GATE_INPUT,
		PART5_GATE_INPUT, PART6_GATE_INPUT, PART7_GATE_INPUT, PART8_GATE_INPUT,
		AMOUNT_CV_INPUT, TRIGGER_CV_INPUT, PROBABILITY_CV_INPUT, SYNC_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		PART1_GATE_OUTPUT, PART2_GATE_OUTPUT, PART3_GATE_OUTPUT, PART4_GATE_OUTPUT,
		PART5_GATE_OUTPUT, PART6_GATE_OUTPUT, PART7_GATE_OUTPUT, PART8_GATE_OUTPUT,
		PART1_ACCENT_OUTPUT, PART2_ACCENT_OUTPUT, PART3_ACCENT_OUTPUT, PART4_ACCENT_OUTPUT,
		PART5_ACCENT_OUTPUT, PART6_ACCENT_OUTPUT, PART7_ACCENT_OUTPUT, PART8_ACCENT_OUTPUT,
		SYNC_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId { LIGHTS_LEN };

	struct PartSettings {
		int transform = 0;
		int echoRepeats = 2, echoDecay = 70, echoVar = 0;
		int thinDensity = 70;
		int ratRepeats = 3, ratDecay = 70;
		int flamOffsetMs = 40;
		int rollRateHz = 8, rollDecay = 70;
		int euSteps = 8, euHits = 3, euRotate = 0, euVarHits = 0;
		int amount = 100;
		int chokeGroup = 0;
		bool gateWidthFixed = false;
		int accentDecay = 70;
		int durationBars = 0;
		int onExpiry = 1; // Next
		int targetTransform = 1; // Echo
	};
	PartSettings parts[8];

	struct PendEvt { bool active = false; uint64_t at = 0; float accent = 10.f; };
	struct PartState {
		bool prevGate = false;
		uint64_t lastOnsetAt = 0;
		float lastInterval = 0.f; // samples, 0 = unset
		float lastGateDur = 0.f;  // samples
		uint64_t gateStartAt = 0;
		int gateOutRemain = 0;
		float accentNow = 0.f;
		bool passFollow = false;
		int gatesThisBar = 0;
		int barsElapsed = 0;
		int euCounter = 0;
		uint64_t rollNextAt = 0;
		int rollIndex = 0;
		uint32_t seed = 1;
		uint64_t onsetCount = 0;
		int curEchoRepeats = 2;
		int curEuHits = 3;
		PendEvt pend[16] = {};
	};
	PartState pstate[8];
	int curPart = 0;
	int curSection = 0;
	int lastPart = -1, lastSection = -1;
	int poolIds[11];
	float lastPool[11] = {};
	std::recursive_mutex dataMutex;
	std::mt19937 rng{987654321u};
	bool probLatchActive = true;
	bool prevTriggerBtn = false;
	int syncOutRemain = 0;
	uint64_t nowSamples = 0;
	float lastSr = 44100.f;
	dsp::SchmittTrigger triggerCvTrig;
	dsp::SchmittTrigger syncInTrig;
	dsp::SchmittTrigger probTrig;
	bool statusDirty = true;
	std::string statusText = "Part 1: Off, amount 100%";

	float paramVal(int id) { return ttdSan(params[id].getValue()); }
	int paramInt(int id) { return (int) std::round(paramVal(id)); }
	static int poolParamId(int kind, int slot) {
		if (kind == 1) return EDITOR_SELECT_1_PARAM + slot - 1;
		if (kind == 2) return EDITOR_SWITCH_1_PARAM;
		return EDITOR_KNOB_1_PARAM + slot - 1;
	}
	int rndInt(int lo, int hi) {
		if (hi <= lo) return lo;
		return lo + (int) std::uniform_int_distribution<int>(lo, hi)(rng);
	}
	float rnd01() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng); }

	int poolField(int section, int transform, int kind, int slot) {
		if (section == 1) { // Part Settings
			if (kind == 1 && slot == 1) return TTD_CHOE;
			if (kind == 2) return TTD_GATEWIDTH;
			if (kind == 0 && slot == 1) return TTD_AMOUNT;
			if (kind == 0 && slot == 2) return TTD_ACCDECAY;
			return TTD_NONE;
		}
		if (section == 2) { // Timeline
			if (kind == 1 && slot == 1) return TTD_EXPIRY;
			if (kind == 1 && slot == 2) return TTD_TARGET;
			if (kind == 0 && slot == 1) return TTD_DURBARS;
			return TTD_NONE;
		}
		if (kind == 1 && slot == 1) return TTD_TRANSSEL;
		switch (transform) {
			case 1: // Echo
				if (kind == 0 && slot == 1) return TTD_REPEATS;
				if (kind == 0 && slot == 2) return TTD_DECAY;
				if (kind == 0 && slot == 3) return TTD_VARREP;
				break;
			case 2: // Thin
				if (kind == 0 && slot == 1) return TTD_DENSITY;
				break;
			case 3: // Ratchet
				if (kind == 0 && slot == 1) return TTD_REPEATS;
				if (kind == 0 && slot == 2) return TTD_DECAY;
				break;
			case 4: // Flam
				if (kind == 0 && slot == 1) return TTD_OFFSETMS;
				break;
			case 5: // Roll
				if (kind == 0 && slot == 1) return TTD_RATEHZ;
				if (kind == 0 && slot == 2) return TTD_DECAY;
				break;
			case 6: // Euclidean
				if (kind == 1 && slot == 2) return TTD_STEPS;
				if (kind == 1 && slot == 3) return TTD_HITS;
				if (kind == 0 && slot == 1) return TTD_ROTATE;
				if (kind == 0 && slot == 2) return TTD_VARHITS;
				break;
			default: break;
		}
		return TTD_NONE;
	}

	TropicTransformD() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(BYPASS_SWITCH_PARAM, 0.f, 1.f, 0.f, "Bypass", {"Off", "On"});
		configParam(GLOBAL_AMOUNT_KNOB_PARAM, 0.f, 100.f, 100.f, "Global Amount", "%");
		configButton(TRANSFORM_TRIGGER_PARAM, "Transform Trigger");
		configSwitch(PROB_ENABLE_SWITCH_PARAM, 0.f, 1.f, 0.f, "Transform Probability Enable", {"Off", "On"});
		configSwitch(SYNC_MODE_SELECTOR_PARAM, 0.f, 2.f, 0.f, "Timeline Sync Mode", {"Off", "Lead", "Follow"});
		configButton<TTDStatusQuantity>(STATUS_PARAM, "Transform status (read only)");
		{
			std::vector<std::string> labels;
			for (int i = 1; i <= 8; i++) labels.push_back(string::f("Part %d", i));
			configSwitch(PART_SELECTOR_PARAM, 0.f, 7.f, 0.f, "Part", labels);
		}
		configSwitch(SECTION_SELECTOR_PARAM, 0.f, 2.f, 0.f, "Section", {"Transform", "Part Settings", "Timeline"});
		configParam<TTDPoolSelectQuantity>(EDITOR_SELECT_1_PARAM, 0.f, 16.f, 0.f, "Editor Selector 1");
		configParam<TTDPoolSelectQuantity>(EDITOR_SELECT_2_PARAM, 0.f, 16.f, 0.f, "Editor Selector 2");
		configParam<TTDPoolSelectQuantity>(EDITOR_SELECT_3_PARAM, 0.f, 16.f, 0.f, "Editor Selector 3");
		for (int s = 1; s <= 3; s++) {
			getParamQuantity(EDITOR_SELECT_1_PARAM + s - 1)->snapEnabled = true;
			if (auto* q = dynamic_cast<TTDPoolSelectQuantity*>(getParamQuantity(EDITOR_SELECT_1_PARAM + s - 1))) q->slot = s;
		}
		configParam<TTDPoolSwitchQuantity>(EDITOR_SWITCH_1_PARAM, 0.f, 1.f, 0.f, "Editor Switch");
		getParamQuantity(EDITOR_SWITCH_1_PARAM)->snapEnabled = true;
		for (int k = 1; k <= 7; k++) {
			configParam<TTDPoolKnobQuantity>(EDITOR_KNOB_1_PARAM + k - 1, -100.f, 255.f, 0.f, "Editor Control");
			if (auto* q = dynamic_cast<TTDPoolKnobQuantity*>(getParamQuantity(EDITOR_KNOB_1_PARAM + k - 1))) q->slot = k;
		}
		poolIds[0] = EDITOR_SELECT_1_PARAM; poolIds[1] = EDITOR_SELECT_2_PARAM; poolIds[2] = EDITOR_SELECT_3_PARAM;
		poolIds[3] = EDITOR_SWITCH_1_PARAM;
		for (int k = 0; k < 7; k++) poolIds[4 + k] = EDITOR_KNOB_1_PARAM + k;
		for (int i = 0; i < 8; i++)
			configSwitch(MUTE_1_PARAM + i, 0.f, 1.f, 0.f, string::f("Part %d Mute", i + 1), {"Off", "On"});
		configInput(PART1_GATE_INPUT, "Part 1 Gate Input");
		configInput(PART2_GATE_INPUT, "Part 2 Gate Input");
		configInput(PART3_GATE_INPUT, "Part 3 Gate Input");
		configInput(PART4_GATE_INPUT, "Part 4 Gate Input");
		configInput(PART5_GATE_INPUT, "Part 5 Gate Input");
		configInput(PART6_GATE_INPUT, "Part 6 Gate Input");
		configInput(PART7_GATE_INPUT, "Part 7 Gate Input");
		configInput(PART8_GATE_INPUT, "Part 8 Gate Input");
		configInput(AMOUNT_CV_INPUT, "Amount CV Input");
		configInput(TRIGGER_CV_INPUT, "Transform Trigger CV Input");
		configInput(PROBABILITY_CV_INPUT, "Transform Probability CV Input");
		configInput(SYNC_INPUT, "Timeline Sync Input");
		configOutput(PART1_GATE_OUTPUT, "Part 1 Gate Output");
		configOutput(PART2_GATE_OUTPUT, "Part 2 Gate Output");
		configOutput(PART3_GATE_OUTPUT, "Part 3 Gate Output");
		configOutput(PART4_GATE_OUTPUT, "Part 4 Gate Output");
		configOutput(PART5_GATE_OUTPUT, "Part 5 Gate Output");
		configOutput(PART6_GATE_OUTPUT, "Part 6 Gate Output");
		configOutput(PART7_GATE_OUTPUT, "Part 7 Gate Output");
		configOutput(PART8_GATE_OUTPUT, "Part 8 Gate Output");
		configOutput(PART1_ACCENT_OUTPUT, "Part 1 Accent Output");
		configOutput(PART2_ACCENT_OUTPUT, "Part 2 Accent Output");
		configOutput(PART3_ACCENT_OUTPUT, "Part 3 Accent Output");
		configOutput(PART4_ACCENT_OUTPUT, "Part 4 Accent Output");
		configOutput(PART5_ACCENT_OUTPUT, "Part 5 Accent Output");
		configOutput(PART6_ACCENT_OUTPUT, "Part 6 Accent Output");
		configOutput(PART7_ACCENT_OUTPUT, "Part 7 Accent Output");
		configOutput(PART8_ACCENT_OUTPUT, "Part 8 Accent Output");
		configOutput(SYNC_OUTPUT, "Timeline Sync Output");
		for (int i = 0; i < 8; i++) pstate[i].seed = 0x9E3779B9u * (uint32_t) (i + 1) + 12345u;
		loadPool();
		snapshotPool();
	}

	void rerollGenerative(int part) {
		PartSettings& ps = parts[part];
		PartState& st = pstate[part];
		st.seed = (uint32_t) rng();
		st.curEchoRepeats = ttdClampi(ps.echoRepeats + rndInt(-ps.echoVar, ps.echoVar), 0, 7);
		int hv = rndInt(-ps.euVarHits, ps.euVarHits);
		st.curEuHits = ttdClampi(ps.euHits + hv, 1, 16);
	}

	void loadPool() {
		PartSettings& ps = parts[curPart];
		if (curSection == 1) {
			params[poolParamId(1, 1)].setValue((float) ps.chokeGroup);
			params[EDITOR_SWITCH_1_PARAM].setValue(ps.gateWidthFixed ? 1.f : 0.f);
			params[poolParamId(0, 1)].setValue((float) ps.amount);
			params[poolParamId(0, 2)].setValue((float) ps.accentDecay);
			return;
		}
		if (curSection == 2) {
			params[poolParamId(1, 1)].setValue((float) ps.onExpiry);
			params[poolParamId(1, 2)].setValue((float) ps.targetTransform);
			params[poolParamId(0, 1)].setValue((float) ps.durationBars);
			return;
		}
		params[poolParamId(1, 1)].setValue((float) ps.transform);
		switch (ps.transform) {
			case 1:
				params[poolParamId(0, 1)].setValue((float) ps.echoRepeats);
				params[poolParamId(0, 2)].setValue((float) ps.echoDecay);
				params[poolParamId(0, 3)].setValue((float) ps.echoVar);
				break;
			case 2:
				params[poolParamId(0, 1)].setValue((float) ps.thinDensity);
				break;
			case 3:
				params[poolParamId(0, 1)].setValue((float) ps.ratRepeats);
				params[poolParamId(0, 2)].setValue((float) ps.ratDecay);
				break;
			case 4:
				params[poolParamId(0, 1)].setValue((float) ps.flamOffsetMs);
				break;
			case 5:
				params[poolParamId(0, 1)].setValue((float) ps.rollRateHz);
				params[poolParamId(0, 2)].setValue((float) ps.rollDecay);
				break;
			case 6:
				params[poolParamId(1, 2)].setValue((float) ps.euSteps);
				params[poolParamId(1, 3)].setValue((float) ps.euHits);
				params[poolParamId(0, 1)].setValue((float) ps.euRotate);
				params[poolParamId(0, 2)].setValue((float) ps.euVarHits);
				break;
			default: break;
		}
	}

	void snapshotPool() {
		for (int i = 0; i < 11; i++) lastPool[i] = params[poolIds[i]].getValue();
	}

	bool storePool() {
		PartSettings& ps = parts[curPart];
		bool transformChanged = false;
		if (curSection == 1) {
			ps.chokeGroup = ttdClampi(paramInt(poolParamId(1, 1)), 0, 3);
			ps.gateWidthFixed = paramVal(EDITOR_SWITCH_1_PARAM) > 0.5f;
			ps.amount = ttdClampi(paramInt(poolParamId(0, 1)), 0, 100);
			ps.accentDecay = ttdClampi(paramInt(poolParamId(0, 2)), 0, 100);
			return transformChanged;
		}
		if (curSection == 2) {
			ps.onExpiry = ttdClampi(paramInt(poolParamId(1, 1)), 0, 5);
			ps.targetTransform = ttdClampi(paramInt(poolParamId(1, 2)), 0, 6);
			ps.durationBars = ttdClampi(paramInt(poolParamId(0, 1)), 0, 64);
			return transformChanged;
		}
		switch (ps.transform) {
			case 1:
				ps.echoRepeats = ttdClampi(paramInt(poolParamId(0, 1)), 0, 7);
				ps.echoDecay = ttdClampi(paramInt(poolParamId(0, 2)), 0, 100);
				ps.echoVar = ttdClampi(paramInt(poolParamId(0, 3)), 0, 3);
				pstate[curPart].curEchoRepeats = ps.echoRepeats;
				break;
			case 2:
				ps.thinDensity = ttdClampi(paramInt(poolParamId(0, 1)), 10, 100);
				break;
			case 3:
				ps.ratRepeats = ttdClampi(paramInt(poolParamId(0, 1)), 1, 8);
				ps.ratDecay = ttdClampi(paramInt(poolParamId(0, 2)), 0, 100);
				break;
			case 4:
				ps.flamOffsetMs = ttdClampi(paramInt(poolParamId(0, 1)), 10, 100);
				break;
			case 5:
				ps.rollRateHz = ttdClampi(paramInt(poolParamId(0, 1)), 2, 20);
				ps.rollDecay = ttdClampi(paramInt(poolParamId(0, 2)), 0, 100);
				break;
			case 6:
				ps.euSteps = ttdClampi(paramInt(poolParamId(1, 2)), 3, 16);
				ps.euHits = ttdClampi(paramInt(poolParamId(1, 3)), 1, 16);
				ps.euRotate = ttdClampi(paramInt(poolParamId(0, 1)), 0, 15);
				ps.euVarHits = ttdClampi(paramInt(poolParamId(0, 2)), 0, 3);
				break;
			default: break;
		}
		int wantT = ttdClampi(paramInt(poolParamId(1, 1)), 0, 6);
		if (wantT != ps.transform) {
			ps.transform = wantT;
			transformChanged = true;
			pstate[curPart].euCounter = 0;
			for (auto& ev : pstate[curPart].pend) ev.active = false;
			rerollGenerative(curPart);
			statusDirty = true;
		}
		pstate[curPart].curEuHits = ps.euHits;
		return transformChanged;
	}

	void syncEditor() {
		int pt = ttdClampi(paramInt(PART_SELECTOR_PARAM), 0, 7);
		int sec = ttdClampi(paramInt(SECTION_SELECTOR_PARAM), 0, 2);
		if (pt != lastPart || sec != lastSection) {
			if (lastPart >= 0) storePool();
			curPart = pt; curSection = sec;
			loadPool();
			snapshotPool();
		} else {
			bool tc = storePool();
			if (tc) loadPool();
			snapshotPool();
		}
		lastPart = pt; lastSection = sec;
		statusDirty = true;
	}

	void resetPartDefaults(int part) {
		parts[part] = PartSettings();
		pstate[part] = PartState();
		pstate[part].seed = (uint32_t) rng();
		rerollGenerative(part);
	}

	json_t* dataToJson() override {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		syncEditor();
		json_t* rootJ = json_object();
		json_t* partsJ = json_array();
		for (int i = 0; i < 8; i++) {
			PartSettings& ps = parts[i];
			json_t* o = json_object();
			json_object_set_new(o, "transform", json_integer(ps.transform));
			json_object_set_new(o, "echoRepeats", json_integer(ps.echoRepeats));
			json_object_set_new(o, "echoDecay", json_integer(ps.echoDecay));
			json_object_set_new(o, "echoVar", json_integer(ps.echoVar));
			json_object_set_new(o, "thinDensity", json_integer(ps.thinDensity));
			json_object_set_new(o, "ratRepeats", json_integer(ps.ratRepeats));
			json_object_set_new(o, "ratDecay", json_integer(ps.ratDecay));
			json_object_set_new(o, "flamOffsetMs", json_integer(ps.flamOffsetMs));
			json_object_set_new(o, "rollRateHz", json_integer(ps.rollRateHz));
			json_object_set_new(o, "rollDecay", json_integer(ps.rollDecay));
			json_object_set_new(o, "euSteps", json_integer(ps.euSteps));
			json_object_set_new(o, "euHits", json_integer(ps.euHits));
			json_object_set_new(o, "euRotate", json_integer(ps.euRotate));
			json_object_set_new(o, "euVarHits", json_integer(ps.euVarHits));
			json_object_set_new(o, "amount", json_integer(ps.amount));
			json_object_set_new(o, "chokeGroup", json_integer(ps.chokeGroup));
			json_object_set_new(o, "gateWidthFixed", json_boolean(ps.gateWidthFixed));
			json_object_set_new(o, "accentDecay", json_integer(ps.accentDecay));
			json_object_set_new(o, "durationBars", json_integer(ps.durationBars));
			json_object_set_new(o, "onExpiry", json_integer(ps.onExpiry));
			json_object_set_new(o, "targetTransform", json_integer(ps.targetTransform));
			json_array_append_new(partsJ, o);
		}
		json_object_set_new(rootJ, "parts", partsJ);
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		Module::dataFromJson(rootJ);
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		for (int i = 0; i < 8; i++) {
			parts[i] = PartSettings();
			pstate[i] = PartState();
			pstate[i].seed = 0x9E3779B9u * (uint32_t) (i + 1) + 12345u;
		}
		probLatchActive = true;
		if (rootJ) {
			json_t* partsJ = json_object_get(rootJ, "parts");
			if (partsJ && json_is_array(partsJ)) {
				for (int i = 0; i < 8 && i < (int) json_array_size(partsJ); i++) {
					json_t* o = json_array_get(partsJ, i);
					if (!o || !json_is_object(o)) continue;
					PartSettings& ps = parts[i];
					auto getI = [&](const char* key, int dflt) {
						json_t* v = json_object_get(o, key);
						return (v && json_is_number(v) && std::isfinite((float) json_number_value(v)))
							? (int) std::round(json_number_value(v)) : dflt;
					};
					ps.transform = ttdClampi(getI("transform", 0), 0, 6);
					ps.echoRepeats = ttdClampi(getI("echoRepeats", 2), 0, 7);
					ps.echoDecay = ttdClampi(getI("echoDecay", 70), 0, 100);
					ps.echoVar = ttdClampi(getI("echoVar", 0), 0, 3);
					ps.thinDensity = ttdClampi(getI("thinDensity", 70), 10, 100);
					ps.ratRepeats = ttdClampi(getI("ratRepeats", 3), 1, 8);
					ps.ratDecay = ttdClampi(getI("ratDecay", 70), 0, 100);
					ps.flamOffsetMs = ttdClampi(getI("flamOffsetMs", 40), 10, 100);
					ps.rollRateHz = ttdClampi(getI("rollRateHz", 8), 2, 20);
					ps.rollDecay = ttdClampi(getI("rollDecay", 70), 0, 100);
					ps.euSteps = ttdClampi(getI("euSteps", 8), 3, 16);
					ps.euHits = ttdClampi(getI("euHits", 3), 1, 16);
					ps.euRotate = ttdClampi(getI("euRotate", 0), 0, 15);
					ps.euVarHits = ttdClampi(getI("euVarHits", 0), 0, 3);
					ps.amount = ttdClampi(getI("amount", 100), 0, 100);
					ps.chokeGroup = ttdClampi(getI("chokeGroup", 0), 0, 3);
					json_t* gw = json_object_get(o, "gateWidthFixed");
					if (gw) ps.gateWidthFixed = json_boolean_value(gw);
					ps.accentDecay = ttdClampi(getI("accentDecay", 70), 0, 100);
					ps.durationBars = ttdClampi(getI("durationBars", 0), 0, 64);
					ps.onExpiry = ttdClampi(getI("onExpiry", 1), 0, 5);
					ps.targetTransform = ttdClampi(getI("targetTransform", 1), 0, 6);
				}
			}
		}
		for (int i = 0; i < 8; i++) rerollGenerative(i);
		curPart = ttdClampi(paramInt(PART_SELECTOR_PARAM), 0, 7);
		curSection = ttdClampi(paramInt(SECTION_SELECTOR_PARAM), 0, 2);
		lastPart = lastSection = -1;
		loadPool();
		snapshotPool();
		statusDirty = true;
	}

	// ---- Playback engine ----
	bool partMuted(int part) {
		switch (part) {
			case 0: return paramVal(MUTE_1_PARAM) > 0.5f;
			case 1: return paramVal(MUTE_2_PARAM) > 0.5f;
			case 2: return paramVal(MUTE_3_PARAM) > 0.5f;
			case 3: return paramVal(MUTE_4_PARAM) > 0.5f;
			case 4: return paramVal(MUTE_5_PARAM) > 0.5f;
			case 5: return paramVal(MUTE_6_PARAM) > 0.5f;
			case 6: return paramVal(MUTE_7_PARAM) > 0.5f;
			default: return paramVal(MUTE_8_PARAM) > 0.5f;
		}
	}
	float globalAmount01() {
		float knob = ttdClampf(paramVal(GLOBAL_AMOUNT_KNOB_PARAM), 0.f, 100.f) / 100.f;
		float cv = inputs[AMOUNT_CV_INPUT].isConnected()
			? ttdClamp01(ttdSan(inputs[AMOUNT_CV_INPUT].getVoltage(0)) / 10.f) : 1.f;
		return knob * cv;
	}
	float effAmount(int part) {
		return ttdClamp01((float) parts[part].amount / 100.f * globalAmount01());
	}
	bool syncModeFollow() { return paramInt(SYNC_MODE_SELECTOR_PARAM) == 2; }
	bool syncModeLead() { return paramInt(SYNC_MODE_SELECTOR_PARAM) == 1; }
	bool dryMode() {
		if (paramVal(BYPASS_SWITCH_PARAM) > 0.5f) return true;
		if (paramVal(PROB_ENABLE_SWITCH_PARAM) > 0.5f && inputs[PROBABILITY_CV_INPUT].isConnected())
			return !probLatchActive;
		return false;
	}
	static uint32_t hash32(uint32_t x) {
		x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
		return x;
	}
	float hash01(uint32_t seed, uint64_t a, uint64_t b) {
		uint32_t h = hash32(seed ^ (uint32_t) (a * 2654435761ull) ^ (uint32_t) (b * 40503ull + 0x9E3779B9ull));
		return (float) h / 4294967296.f;
	}
	void applyChoke(int src) {
		int g = parts[src].chokeGroup;
		if (g <= 0) return;
		for (int m = 0; m < 8; m++) {
			if (m == src || parts[m].chokeGroup != g) continue;
			pstate[m].gateOutRemain = 0;
			pstate[m].passFollow = false;
			for (auto& ev : pstate[m].pend) ev.active = false;
		}
	}
	int fixedWidthSamples() { return std::max(1, (int) std::round(0.010f * lastSr)); }
	void emitPulse(int part, float accent, int widthSamp) {
		PartState& st = pstate[part];
		applyChoke(part);
		st.gateOutRemain = std::max(st.gateOutRemain, std::max(1, widthSamp));
		st.accentNow = accent;
	}
	void schedulePulse(int part, uint64_t delaySamp, float accent) {
		PartState& st = pstate[part];
		for (auto& ev : st.pend) {
			if (!ev.active) { ev.active = true; ev.at = nowSamples + delaySamp; ev.accent = accent; return; }
		}
	}
	void mainHit(int part, float accent = 10.f) {
		PartState& st = pstate[part];
		applyChoke(part);
		st.accentNow = accent;
		if (parts[part].gateWidthFixed) st.gateOutRemain = std::max(st.gateOutRemain, fixedWidthSamples());
		else st.passFollow = true;
	}
	void expiredAdvance(int part, bool viaSync) {
		PartSettings& ps = parts[part];
		PartState& st = pstate[part];
		int cur = ps.transform;
		int next = cur;
		switch (ps.onExpiry) {
			case 0: next = cur; break; // Stay: re-roll only
			case 1: next = (cur + 1) % 7; break;
			case 2: next = rndInt(0, 6); break;
			case 3: next = cur >= 6 ? 1 : cur + 1; if (next < 1) next = 1; break;
			case 4: next = 0; break;
			case 5: next = ttdClampi(ps.targetTransform, 0, 6); break;
			default: next = cur; break;
		}
		ps.transform = next;
		st.barsElapsed = 0;
		st.gatesThisBar = 0;
		st.euCounter = 0;
		for (auto& ev : st.pend) ev.active = false;
		rerollGenerative(part);
		if (!viaSync && syncModeLead())
			syncOutRemain = std::max(syncOutRemain, std::max(1, (int) std::round(0.010f * lastSr)));
		statusDirty = true;
	}
	void timelineTick(int part) {
		PartState& st = pstate[part];
		st.gatesThisBar++;
		if (st.gatesThisBar >= 16) {
			st.gatesThisBar = 0;
			st.barsElapsed++;
			int dur = parts[part].durationBars;
			if (dur > 0 && st.barsElapsed >= dur) expiredAdvance(part, false);
		}
	}

	void handleOnset(int part, float sr) {
		PartSettings& ps = parts[part];
		PartState& st = pstate[part];
		timelineTick(part);
		if (st.lastOnsetAt > 0 && nowSamples > st.lastOnsetAt) {
			float meas = (float) (nowSamples - st.lastOnsetAt);
			st.lastInterval = st.lastInterval <= 0.f ? meas : 0.5f * st.lastInterval + 0.5f * meas;
		}
		st.lastOnsetAt = nowSamples;
		st.gateStartAt = nowSamples;
		st.onsetCount++;
		if (dryMode()) return;
		float eff = effAmount(part);
		int fixedW = fixedWidthSamples();
		int nominalW = fixedW;
		switch (ps.transform) {
			case 0: mainHit(part); break;
			case 1: { // Echo
				mainHit(part);
				int reps = ttdClampi(st.curEchoRepeats, 0, 7);
				float delayBase = st.lastInterval > 0.f ? st.lastInterval * 0.5f : 0.120f * sr;
				float decay01 = (float) ps.echoDecay / 100.f;
				for (int k = 1; k <= reps; k++) {
					float chance = std::pow(decay01, (float) k) * eff;
					if (eff <= 0.f) chance = 0.f;
					if (rnd01() < chance)
						schedulePulse(part, (uint64_t) std::round((float) k * delayBase), 10.f * std::pow((float) ps.accentDecay / 100.f, (float) k));
				}
				break;
			}
			case 2: { // Thin (deterministic hash)
				float density01 = (float) ps.thinDensity / 100.f;
				float threshold = 1.f - (1.f - density01) * eff;
				float h = hash01(st.seed, st.onsetCount, (uint64_t) st.barsElapsed);
				if (h < threshold) mainHit(part);
				break;
			}
			case 3: { // Ratchet
				mainHit(part);
				int reps = ttdClampi(ps.ratRepeats, 1, 8);
				float dur = st.lastGateDur > 0.f ? st.lastGateDur : (st.lastInterval > 0.f ? st.lastInterval : 0.100f * sr);
				float spacing = std::max(1.f, dur / (float) reps);
				float decay01 = (float) ps.ratDecay / 100.f;
				float accDecay = (float) ps.accentDecay / 100.f;
				for (int k = 1; k < reps; k++) {
					float acc = 10.f * std::pow(decay01 * accDecay, (float) k);
					schedulePulse(part, (uint64_t) std::round((float) k * spacing), acc);
				}
				(void) nominalW;
				break;
			}
			case 4: { // Flam
				emitPulse(part, 5.f, fixedW);
				schedulePulse(part, (uint64_t) std::round((float) ps.flamOffsetMs / 1000.f * sr), 10.f);
				break;
			}
			case 5: // Roll (main hit now; repeats while held)
				mainHit(part);
				st.rollIndex = 0;
				st.rollNextAt = nowSamples + (uint64_t) std::max(1.f, sr / (float) std::max(1, ps.rollRateHz));
				break;
			case 6: { // Euclidean
				int steps = ttdClampi(ps.euSteps, 3, 16);
				int hits = ttdClampi(st.curEuHits, 1, steps);
				int idx = (st.euCounter + ps.euRotate) % steps;
				bool onPat = ((idx * hits) % steps) < hits;
				st.euCounter = (st.euCounter + 1) % steps;
				if (onPat) mainHit(part, 10.f);
				else if (hash01(st.seed, st.onsetCount, 777ull) < (1.f - eff)) mainHit(part, 6.f);
				break;
			}
			default: mainHit(part); break;
		}
	}

	void process(const ProcessArgs& args) override {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		(void) paramVal(STATUS_PARAM); // status-only display (quantity speaks statusText)
		float sr = args.sampleRate > 0.f ? args.sampleRate : 44100.f;
		lastSr = sr;
		syncEditor();
		nowSamples++;

		bool btn = paramVal(TRANSFORM_TRIGGER_PARAM) > 0.5f;
		bool cvEdge = triggerCvTrig.process(inputs[TRIGGER_CV_INPUT].isConnected()
			? ttdSan(inputs[TRIGGER_CV_INPUT].getVoltage(0)) : 0.f);
		if ((btn && !prevTriggerBtn) || cvEdge) {
			for (int i = 0; i < 8; i++) rerollGenerative(i);
			statusDirty = true;
		}
		prevTriggerBtn = btn;

		if (paramVal(PROB_ENABLE_SWITCH_PARAM) > 0.5f && inputs[PROBABILITY_CV_INPUT].isConnected()) {
			float v = ttdSan(inputs[PROBABILITY_CV_INPUT].getVoltage(0));
			if (probTrig.process(v)) {
				float chance = ttdClamp01(v / 10.f);
				probLatchActive = rnd01() < chance;
			}
		} else {
			probTrig.process(0.f);
			probLatchActive = true;
		}
		if (syncInTrig.process(inputs[SYNC_INPUT].isConnected() ? ttdSan(inputs[SYNC_INPUT].getVoltage(0)) : 0.f)) {
			if (syncModeFollow()) {
				for (int i = 0; i < 8; i++)
					if (parts[i].durationBars > 0) expiredAdvance(i, true);
			}
		}
		if (syncOutRemain > 0) syncOutRemain--;
		outputs[SYNC_OUTPUT].setVoltage(syncOutRemain > 0 ? 10.f : 0.f);

		bool dry = dryMode();
		int fixedW = fixedWidthSamples();
		for (int part = 0; part < 8; part++) {
			PartSettings& ps = parts[part];
			PartState& st = pstate[part];
			bool muted = partMuted(part);
			bool gh = inputs[PART1_GATE_INPUT + part].isConnected()
				&& ttdSan(inputs[PART1_GATE_INPUT + part].getVoltage(0)) >= 1.f;
			bool rise = gh && !st.prevGate;
			bool fall = !gh && st.prevGate;
			st.prevGate = gh;
			if (rise) {
				st.gateStartAt = nowSamples;
				if (!muted) handleOnset(part, sr);
			}
			if (fall) {
				if (nowSamples > st.gateStartAt)
					st.lastGateDur = (float) (nowSamples - st.gateStartAt);
				st.passFollow = false;
			}
			// Scheduled pulses
			if (!muted && !dry) {
				for (auto& ev : st.pend) {
					if (ev.active && nowSamples >= ev.at) {
						ev.active = false;
						emitPulse(part, ev.accent, fixedW);
					}
				}
				// Roll while held
				if (ps.transform == 5 && gh) {
					while (nowSamples >= st.rollNextAt && st.rollNextAt > 0) {
						st.rollIndex++;
						float d01 = (float) ps.rollDecay / 100.f;
						float a01 = (float) ps.accentDecay / 100.f;
						emitPulse(part, 10.f * std::pow(d01 * a01, (float) st.rollIndex), fixedW);
						st.rollNextAt += (uint64_t) std::max(1.f, sr / (float) std::max(1, ps.rollRateHz));
					}
				}
			}
			if (st.gateOutRemain > 0) st.gateOutRemain--;

			bool gateHigh = false;
			float accentV = 0.f;
			if (muted) {
				gateHigh = false;
			} else if (dry) {
				gateHigh = gh;
				accentV = gh ? 10.f : 0.f;
			} else {
				gateHigh = (st.passFollow && gh) || st.gateOutRemain > 0;
				accentV = gateHigh ? st.accentNow : 0.f;
			}
			outputs[PART1_GATE_OUTPUT + part].setVoltage(gateHigh ? 10.f : 0.f);
			outputs[PART1_ACCENT_OUTPUT + part].setVoltage(ttdClampf(ttdSan(accentV), 0.f, 10.f));
		}
		updateStatusIfNeeded();
	}

	void updateStatusIfNeeded() {
		int effPct = (int) std::round(effAmount(curPart) * 100.f);
		std::string key = string::f("%d|%d|%d|%d", curPart, parts[curPart].transform, effPct, probLatchActive ? 1 : 0);
		static std::string lastKey;
		if (key == lastKey && !statusDirty) return;
		lastKey = key;
		statusText = string::f("Part %d: %s, amount %d%%", curPart + 1,
			TTD_TRANSFORM_NAMES[ttdClampi(parts[curPart].transform, 0, 6)], effPct);
		if (paramVal(PROB_ENABLE_SWITCH_PARAM) > 0.5f && !probLatchActive)
			statusText += ", probability dry";
		statusDirty = false;
	}

	// __STATUS__
};

static std::string ttdPoolDisplay(TropicTransformD* m, int field, float v) {
	(void) m;
	if (field == TTD_NONE) return "Unused";
	auto iv = [&](float lo, float hi) { return ttdClampi((int) std::round(v), (int) lo, (int) hi); };
	switch (field) {
		case TTD_REPEATS: return string::f("%d repeats", iv(0, 8));
		case TTD_DECAY: return string::f("%d%%", iv(0, 100));
		case TTD_VARREP: return string::f("±%d repeats", iv(0, 3));
		case TTD_DENSITY: return string::f("%d%% density", iv(10, 100));
		case TTD_OFFSETMS: return string::f("%d ms", iv(10, 100));
		case TTD_RATEHZ: return string::f("%d Hz", iv(2, 20));
		case TTD_STEPS: return string::f("%d steps", iv(3, 16));
		case TTD_HITS: return string::f("%d hits", iv(1, 16));
		case TTD_ROTATE: return string::f("Rotate %d", iv(0, 15));
		case TTD_VARHITS: return string::f("±%d hits", iv(0, 3));
		case TTD_AMOUNT: return string::f("%d%%", iv(0, 100));
		case TTD_CHOE: {
			int g = iv(0, 3);
			return g == 0 ? "None" : string::f("Group %d", g);
		}
		case TTD_GATEWIDTH: return v > 0.5f ? "Fixed Trigger" : "Pass";
		case TTD_ACCDECAY: return string::f("%d%%", iv(0, 100));
		case TTD_DURBARS: {
			int b = iv(0, 64);
			return b == 0 ? "Forever" : string::f("%d bars", b);
		}
		case TTD_EXPIRY: return TTD_EXPIRY_NAMES[iv(0, 5)];
		case TTD_TARGET: return TTD_TRANSFORM_NAMES[iv(0, 6)];
		case TTD_TRANSSEL: return TTD_TRANSFORM_NAMES[iv(0, 6)];
		default: return string::f("%.0f", (double) v);
	}
}

static std::string ttdPoolFieldLabel(int field, int kind, int slot) {
	switch (field) {
		case TTD_REPEATS: return "Echo repeats";
		case TTD_DECAY: return "Echo decay percent";
		case TTD_VARREP: return "Echo variation repeats";
		case TTD_DENSITY: return "Thin density percent";
		case TTD_OFFSETMS: return "Flam offset milliseconds";
		case TTD_RATEHZ: return "Roll rate hertz";
		case TTD_STEPS: return "Euclidean steps";
		case TTD_HITS: return "Euclidean hits";
		case TTD_ROTATE: return "Euclidean rotate";
		case TTD_VARHITS: return "Euclidean variation hits";
		case TTD_AMOUNT: return "Part amount percent";
		case TTD_CHOE: return "Choke group";
		case TTD_GATEWIDTH: return "Gate width mode";
		case TTD_ACCDECAY: return "Accent decay percent";
		case TTD_DURBARS: return "Timeline duration bars";
		case TTD_EXPIRY: return "Timeline on expiry";
		case TTD_TARGET: return "Timeline target transform";
		case TTD_TRANSSEL: return "Transform type";
		default: break;
	}
	if (kind == 1) return string::f("Editor selector %d (not applicable)", slot);
	if (kind == 2) return "Editor switch (not applicable)";
	return string::f("Editor control %d (not applicable)", slot);
}
std::string TTDPoolKnobQuantity::getLabel() {
	auto* m = dynamic_cast<TropicTransformD*>(module);
	if (!m) return string::f("Editor control %d", slot);
	int f = m->poolField(m->curSection, m->parts[m->curPart].transform, 0, slot);
	return ttdPoolFieldLabel(f, 0, slot);
}
std::string TTDPoolSelectQuantity::getLabel() {
	auto* m = dynamic_cast<TropicTransformD*>(module);
	if (!m) return string::f("Editor selector %d", slot);
	int f = m->poolField(m->curSection, m->parts[m->curPart].transform, 1, slot);
	return ttdPoolFieldLabel(f, 1, slot);
}
std::string TTDPoolSwitchQuantity::getLabel() {
	auto* m = dynamic_cast<TropicTransformD*>(module);
	if (!m) return "Editor switch";
	int f = m->poolField(m->curSection, m->parts[m->curPart].transform, 2, 1);
	return ttdPoolFieldLabel(f, 2, 1);
}
std::string TTDPoolKnobQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<TropicTransformD*>(module);
	if (!m) return "Unused";
	int f = m->poolField(m->curSection, m->parts[m->curPart].transform, 0, slot);
	if (f == TTD_NONE) return "Unused";
	return ttdPoolDisplay(m, f, getValue());
}
std::string TTDPoolSelectQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<TropicTransformD*>(module);
	if (!m) return "Unused";
	int f = m->poolField(m->curSection, m->parts[m->curPart].transform, 1, slot);
	if (f == TTD_NONE) return "Unused";
	return ttdPoolDisplay(m, f, getValue());
}
void TTDPoolSelectQuantity::setDisplayValueString(std::string s) {
	float v = 0.f;
	if (ttdParseFloat(s, &v)) setValue(ttdClampf(v, minValue, maxValue));
}
std::string TTDPoolSwitchQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<TropicTransformD*>(module);
	if (!m) return "Unused";
	int f = m->poolField(m->curSection, m->parts[m->curPart].transform, 2, 1);
	if (f == TTD_NONE) return "Unused";
	return ttdPoolDisplay(m, f, getValue());
}
void TTDPoolSwitchQuantity::setDisplayValueString(std::string s) {
	float v = 0.f;
	if (ttdParseFloat(s, &v)) setValue(ttdClampf(v, minValue, maxValue));
}
std::string TTDStatusQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<TropicTransformD*>(module);
	if (!m) return "Part 1: Off, amount 100%";
	std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
	return m->statusText;
}

static void ttdWithHistory(TropicTransformD* m, std::function<void()> fn) {
	json_t* oldJ = m->toJson();
	fn();
	history::ModuleChange* h = new history::ModuleChange;
	h->name = "edit Tropic Transform D";
	h->moduleId = m->id;
	h->oldModuleJ = oldJ;
	h->newModuleJ = m->toJson();
	APP->history->push(h);
}

struct TropicTransformDWidget : ModuleWidget {
	TropicTransformDWidget(TropicTransformD* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/TropicTransformD.svg")));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));

		// Strip y=38
		addParam(createParamCentered<CKSS>(Vec(40.f, 38.f), module, TropicTransformD::BYPASS_SWITCH_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(95.f, 38.f), module, TropicTransformD::GLOBAL_AMOUNT_KNOB_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(150.f, 38.f), module, TropicTransformD::TRANSFORM_TRIGGER_PARAM));
		addParam(createParamCentered<CKSS>(Vec(205.f, 38.f), module, TropicTransformD::PROB_ENABLE_SWITCH_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(260.f, 38.f), module, TropicTransformD::SYNC_MODE_SELECTOR_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(330.f, 38.f), module, TropicTransformD::STATUS_PARAM));

		// Editor selectors y=82
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(60.f, 82.f), module, TropicTransformD::PART_SELECTOR_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(140.f, 82.f), module, TropicTransformD::SECTION_SELECTOR_PARAM));

		// Pool band y=125
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(55.f, 125.f), module, TropicTransformD::EDITOR_SELECT_1_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(108.f, 125.f), module, TropicTransformD::EDITOR_SELECT_2_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(161.f, 125.f), module, TropicTransformD::EDITOR_SELECT_3_PARAM));
		addParam(createParamCentered<CKSS>(Vec(214.f, 125.f), module, TropicTransformD::EDITOR_SWITCH_1_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(267.f, 125.f), module, TropicTransformD::EDITOR_KNOB_1_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(320.f, 125.f), module, TropicTransformD::EDITOR_KNOB_2_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(373.f, 125.f), module, TropicTransformD::EDITOR_KNOB_3_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(426.f, 125.f), module, TropicTransformD::EDITOR_KNOB_4_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(479.f, 125.f), module, TropicTransformD::EDITOR_KNOB_5_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(532.f, 125.f), module, TropicTransformD::EDITOR_KNOB_6_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(585.f, 125.f), module, TropicTransformD::EDITOR_KNOB_7_PARAM));

		// Mute row y=168
		for (int i = 0; i < 8; i++)
			addParam(createParamCentered<CKSS>(Vec(35.f + (float) i * 40.f, 168.f), module, TropicTransformD::MUTE_1_PARAM + i));

		// Gate inputs y=205 + utility CV inputs
		for (int i = 0; i < 8; i++)
			addInput(createInputCentered<PJ301MPort>(Vec(30.f + (float) i * 40.f, 205.f), module, TropicTransformD::PART1_GATE_INPUT + i));
		addInput(createInputCentered<PJ301MPort>(Vec(590.f, 205.f), module, TropicTransformD::AMOUNT_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(628.f, 205.f), module, TropicTransformD::TRIGGER_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(666.f, 205.f), module, TropicTransformD::PROBABILITY_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(700.f, 205.f), module, TropicTransformD::SYNC_INPUT));

		// Gate outputs y=285
		for (int i = 0; i < 8; i++)
			addOutput(createOutputCentered<PJ301MPort>(Vec(30.f + (float) i * 34.f, 285.f), module, TropicTransformD::PART1_GATE_OUTPUT + i));
		// Accent outputs y=330 + sync out
		for (int i = 0; i < 8; i++)
			addOutput(createOutputCentered<PJ301MPort>(Vec(30.f + (float) i * 34.f, 330.f), module, TropicTransformD::PART1_ACCENT_OUTPUT + i));
		addOutput(createOutputCentered<PJ301MPort>(Vec(680.f, 330.f), module, TropicTransformD::SYNC_OUTPUT));
	}

		void onSelectKey(const SelectKeyEvent& e) override {
		if (warriorIsModuleMenuKey(e.key, e.mods, e.action)) {
			createContextMenu();
			e.consume(this);
			return;
		}
		ModuleWidget::onSelectKey(e);
	}
	void onHoverKey(const HoverKeyEvent& e) override {
		if (warriorIsModuleMenuKey(e.key, e.mods, e.action)) {
			createContextMenu();
			e.consume(this);
			return;
		}
		ModuleWidget::onHoverKey(e);
	}

void appendContextMenu(Menu* menu) override {
	try {
		auto* m = dynamic_cast<TropicTransformD*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Reset Part", "", [=]() {
			ttdWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				m->resetPartDefaults(m->curPart);
				m->loadPool();
				m->snapshotPool();
			});
		}));
		menu->addChild(createMenuItem("Reset All Parts", "", [=]() {
			ttdWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				for (int i = 0; i < 8; i++) m->resetPartDefaults(i);
				m->loadPool();
				m->snapshotPool();
			});
		}));
		} catch (...) {
		// Never throw into Rack menu building (RackAccess catches exceptions).
	}
}
};

Model* modelTropicTransformD = createModel<TropicTransformD, TropicTransformDWidget>("TropicTransformD");
