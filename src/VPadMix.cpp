#include "plugin.hpp"


using simd::float_4;

namespace {

static const int CHANNELS = 8;
static const int BUFFER_SIZE = 128;

struct MonitorPoint {
	float min = INFINITY;
	float max = -INFINITY;
};

} // namespace


struct VPadMix : Module {
	enum ParamId {
		ENUMS(LEVEL_PARAMS, CHANNELS),
		ENUMS(MUTE_PARAMS, CHANNELS),
		MASTER_PARAM,
		TIME_PARAM,
		SCALE_PARAM,
		OFFSET_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		ENUMS(IN_INPUTS, CHANNELS),
		ENUMS(MOD_INPUTS, CHANNELS),
		INPUTS_LEN
	};
	enum OutputId {
		ENUMS(DIRECT_OUTPUTS, CHANNELS),
		SUM_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		ENUMS(MUTE_LIGHTS, CHANNELS),
		LIGHTS_LEN
	};

	MonitorPoint pointBuffer[CHANNELS][BUFFER_SIZE];
	MonitorPoint currentPoint[CHANNELS];
	int bufferIndex = 0;
	int frameIndex = 0;

	VPadMix() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		for (int i = 0; i < CHANNELS; i++) {
			configParam(LEVEL_PARAMS + i, 0.f, 1.f, 1.f, string::f("Channel %d level", i + 1), "%", 0.f, 100.f);
			configSwitch(MUTE_PARAMS + i, 0.f, 1.f, 0.f, string::f("Channel %d mute", i + 1), {"Off", "On"});
			configInput(IN_INPUTS + i, string::f("Channel %d audio", i + 1));
			configInput(MOD_INPUTS + i, string::f("Channel %d level CV", i + 1));
			configOutput(DIRECT_OUTPUTS + i, string::f("Channel %d direct", i + 1));
		}

		configParam(MASTER_PARAM, 0.f, 1.f, 1.f, "Master level", "%", 0.f, 100.f);

		const float maxTime = -std::log2(5e1f);
		const float minTime = -std::log2(5e-3f);
		const float defaultTime = -std::log2(5e-1f);
		configParam(TIME_PARAM, maxTime, minTime, defaultTime, "Display time", " ms/screen", 1 / 2.f, 1000);

		configParam(SCALE_PARAM, 0.f, 8.f, 0.f, "Display scale", " V/screen", 1 / 2.f, 20);
		getParamQuantity(SCALE_PARAM)->snapEnabled = true;
		configParam(OFFSET_PARAM, -10.f, 10.f, 0.f, "Display offset", " V");

		configOutput(SUM_OUTPUT, "Mix sum");
		resetBuffers();
	}

	void resetBuffers() {
		for (int ch = 0; ch < CHANNELS; ch++) {
			currentPoint[ch] = MonitorPoint();
			for (int i = 0; i < BUFFER_SIZE; i++) {
				pointBuffer[ch][i] = MonitorPoint();
			}
		}
		bufferIndex = 0;
		frameIndex = 0;
	}

	void onReset() override {
		resetBuffers();
	}

	void process(const ProcessArgs& args) override {
		if (bufferIndex >= BUFFER_SIZE) {
			bufferIndex = 0;
			frameIndex = 0;
		}

		int sumChannels = 1;
		for (int i = 0; i < CHANNELS; i++) {
			sumChannels = std::max(sumChannels, inputs[IN_INPUTS + i].getChannels());
		}

		float gain[CHANNELS];
		bool muted[CHANNELS];
		for (int i = 0; i < CHANNELS; i++) {
			float cv = inputs[MOD_INPUTS + i].isConnected()
				? clamp(inputs[MOD_INPUTS + i].getVoltage() / 10.f, 0.f, 1.f)
				: 1.f;
			muted[i] = params[MUTE_PARAMS + i].getValue() > 0.5f;
			gain[i] = muted[i] ? 0.f : params[LEVEL_PARAMS + i].getValue() * cv;
			lights[MUTE_LIGHTS + i].setBrightness(muted[i] ? 1.f : 0.f);

			int directChannels = std::max(1, inputs[IN_INPUTS + i].getChannels());
			outputs[DIRECT_OUTPUTS + i].setChannels(directChannels);
		}

		float master = params[MASTER_PARAM].getValue();
		for (int c = 0; c < sumChannels; c += 4) {
			float_4 sum = 0.f;
			for (int i = 0; i < CHANNELS; i++) {
				float_4 ch = inputs[IN_INPUTS + i].getVoltageSimd<float_4>(c) * gain[i];
				outputs[DIRECT_OUTPUTS + i].setVoltageSimd(ch, c);
				sum += ch;
			}
			outputs[SUM_OUTPUT].setVoltageSimd(sum * master, c);
		}
		outputs[SUM_OUTPUT].setChannels(sumChannels);

		for (int i = 0; i < CHANNELS; i++) {
			float monitor = inputs[IN_INPUTS + i].getVoltageSum() * gain[i];
			currentPoint[i].min = std::min(currentPoint[i].min, monitor);
			currentPoint[i].max = std::max(currentPoint[i].max, monitor);
		}

		// This follows Fundamental Scope's recording model: fill the buffer
		// from left to right, then restart at the left edge.
		if (bufferIndex < BUFFER_SIZE) {
			float deltaTime = dsp::exp2_taylor5(-params[TIME_PARAM].getValue()) / BUFFER_SIZE;
			int frameCount = std::max(1, (int) std::ceil(deltaTime * args.sampleRate));
			if (++frameIndex >= frameCount) {
				frameIndex = 0;
				for (int i = 0; i < CHANNELS; i++) {
					pointBuffer[i][bufferIndex] = currentPoint[i];
					currentPoint[i] = MonitorPoint();
				}
				bufferIndex++;
			}
		}
	}
};


struct VPadMixDisplay : TransparentWidget {
	VPadMix* module = NULL;
	ModuleWidget* moduleWidget = NULL;
	int channel = 0;

	void drawBackground(const DrawArgs& args, Rect b) {
		nvgBeginPath(args.vg);
		nvgRect(args.vg, RECT_ARGS(b));
		nvgFillColor(args.vg, nvgRGB(0x08, 0x12, 0x13));
		nvgFill(args.vg);

		nvgStrokeWidth(args.vg, 1.f);
		nvgStrokeColor(args.vg, nvgRGBA(0xd2, 0xdb, 0xcd, 0x35));
		nvgBeginPath(args.vg);
		for (int i = 1; i < 4; i++) {
			float x = b.pos.x + b.size.x * i / 4.f;
			float y = b.pos.y + b.size.y * i / 4.f;
			nvgMoveTo(args.vg, x, b.pos.y);
			nvgLineTo(args.vg, x, b.pos.y + b.size.y);
			nvgMoveTo(args.vg, b.pos.x, y);
			nvgLineTo(args.vg, b.pos.x + b.size.x, y);
		}
		nvgStroke(args.vg);

		nvgStrokeWidth(args.vg, 1.2f);
		nvgStrokeColor(args.vg, nvgRGBA(0xd2, 0xdb, 0xcd, 0x70));
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, b.pos.x, b.pos.y + b.size.y * 0.5f);
		nvgLineTo(args.vg, b.pos.x + b.size.x, b.pos.y + b.size.y * 0.5f);
		nvgStroke(args.vg);
	}

	NVGcolor getTraceColor() {
		if (!moduleWidget)
			return SCHEME_YELLOW;

		PortWidget* input = moduleWidget->getInput(VPadMix::IN_INPUTS + channel);
		CableWidget* cable = APP->scene->rack->getTopCable(input);
		return cable ? cable->color : SCHEME_YELLOW;
	}

	void drawTrace(const DrawArgs& args, Rect b) {
		if (!module)
			return;

		float gain = module->params[VPadMix::SCALE_PARAM].getValue();
		gain = std::pow(2.f, std::round(gain)) / 10.f;
		float offset = module->params[VPadMix::OFFSET_PARAM].getValue();

		NVGcolor traceColor = getTraceColor();

		nvgSave(args.vg);
		nvgScissor(args.vg, RECT_ARGS(b));
		nvgBeginPath(args.vg);
		for (int i = 0; i < BUFFER_SIZE; i++) {
			const MonitorPoint& point = module->pointBuffer[channel][i];
			float max = std::isfinite(point.max) ? point.max : 0.f;
			float min = std::isfinite(point.min) ? point.min : 0.f;
			float voltage = 0.5f * (min + max);
			Vec p;
			p.x = (float) i / (BUFFER_SIZE - 1);
			p.y = (voltage + offset) * gain * -0.5f + 0.5f;
			p = b.interpolate(p);
			if (i == 0)
				nvgMoveTo(args.vg, p.x, p.y);
			else
				nvgLineTo(args.vg, p.x, p.y);
		}
		nvgLineCap(args.vg, NVG_ROUND);
		nvgLineJoin(args.vg, NVG_ROUND);
		nvgStrokeWidth(args.vg, 1.2f);
		nvgStrokeColor(args.vg, traceColor);
		nvgStroke(args.vg);
		nvgResetScissor(args.vg);
		nvgRestore(args.vg);
	}

	void draw(const DrawArgs& args) override {
		Rect b = box.zeroPos();
		drawBackground(args, b);
		drawTrace(args, b);
	}
};


struct VPadMixWidget : ModuleWidget {
	VPadMixWidget(VPadMix* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/panels/VPadMix.svg")));

		addChild(createWidget<ButterScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ButterScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ButterScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ButterScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		const float rowY0 = 16.f;
		const float rowStep = 13.4f;
		const float inputX = 8.5f;
		const float modX = 21.5f;
		const float outputX = 218.f;
		const float masterX = outputX - (modX - inputX);
		const float displayX0 = 43.f;
		const float displayY0 = 26.f;
		const float displaySize = 28.f;
		const float displayGapX = 7.f;
		const float displayGapY = 17.f;

		for (int i = 0; i < CHANNELS; i++) {
			float y = rowY0 + i * rowStep;
			addInput(createInputCentered<ButterPJ301MPort>(mm2px(Vec(inputX, y)), module, VPadMix::IN_INPUTS + i));
			addInput(createInputCentered<ButterPJ301MPort>(mm2px(Vec(modX, y)), module, VPadMix::MOD_INPUTS + i));
			addOutput(createOutputCentered<ButterPJ301MPort>(mm2px(Vec(outputX, y)), module, VPadMix::DIRECT_OUTPUTS + i));

			int row = i / 4;
			int col = i % 4;
			Vec displayPos = Vec(
				displayX0 + col * (displaySize + displayGapX),
				displayY0 + row * (displaySize + displayGapY)
			);
			VPadMixDisplay* display = createWidget<VPadMixDisplay>(mm2px(displayPos));
			display->box.size = mm2px(Vec(displaySize, displaySize));
			display->module = module;
			display->moduleWidget = this;
			display->channel = i;
			addChild(display);

			Vec levelPos = Vec(modX, y);
			addParam(createParamCentered<ButterRoundBlackKnob>(mm2px(levelPos), module, VPadMix::LEVEL_PARAMS + i));

			Vec mutePos = displayPos.plus(Vec(displaySize * 0.5f, displaySize + 6.f));
			addParam(createLightParamCentered<ButterVCVLightLatch<MediumSimpleLight<WhiteLight>>>(mm2px(mutePos), module, VPadMix::MUTE_PARAMS + i, VPadMix::MUTE_LIGHTS + i));
		}

		addParam(createParamCentered<ButterRoundBlackKnob>(mm2px(Vec(masterX, rowY0 + rowStep * 0.5f)), module, VPadMix::TIME_PARAM));
		addParam(createParamCentered<ButterRoundBlackKnob>(mm2px(Vec(masterX, rowY0 + rowStep * 2.5f)), module, VPadMix::SCALE_PARAM));
		addParam(createParamCentered<ButterRoundBlackKnob>(mm2px(Vec(masterX, rowY0 + rowStep * 4.5f)), module, VPadMix::OFFSET_PARAM));
		addParam(createParamCentered<ButterRoundBlackKnob>(mm2px(Vec(masterX, rowY0 + rowStep * 6.5f)), module, VPadMix::MASTER_PARAM));
		addOutput(createOutputCentered<ButterPJ301MPort>(mm2px(Vec(234.f, 28.f)), module, VPadMix::SUM_OUTPUT));
	}
};


Model* modelVPadMix = createModel<VPadMix, VPadMixWidget>("VPadMix");
