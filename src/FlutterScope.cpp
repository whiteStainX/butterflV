#include "plugin.hpp"

#include <algorithm>
#include <cmath>


static const int BUFFER_SIZE = 256;


struct FlutterScope : Module {
	enum ParamIds {
		X_SCALE_PARAM,
		X_POS_PARAM,
		Y_SCALE_PARAM,
		Y_POS_PARAM,
		TIME_PARAM,
		LISSAJOUS_PARAM,
		THRESH_PARAM,
		TRIG_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		X_INPUT,
		Y_INPUT,
		TRIG_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		X_OUTPUT,
		Y_OUTPUT,
		NUM_OUTPUTS
	};
	enum LightIds {
		LISSAJOUS_LIGHT,
		TRIG_LIGHT,
		NUM_LIGHTS
	};

	struct Point {
		float min = INFINITY;
		float max = -INFINITY;
	};

	Point pointBuffer[BUFFER_SIZE][2][PORT_MAX_CHANNELS];
	Point currentPoint[2][PORT_MAX_CHANNELS];
	int channelsX = 0;
	int channelsY = 0;
	int bufferIndex = 0;
	int frameIndex = 0;

	dsp::SchmittTrigger triggers[PORT_MAX_CHANNELS];

	FlutterScope() {
		config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

		configParam(X_SCALE_PARAM, 0.f, 8.f, 0.f, "Ch 1 gain", " V/screen", 1 / 2.f, 20);
		getParamQuantity(X_SCALE_PARAM)->snapEnabled = true;
		configParam(X_POS_PARAM, -10.f, 10.f, 0.f, "Ch 1 offset", " V");
		configParam(Y_SCALE_PARAM, 0.f, 8.f, 0.f, "Ch 2 gain", " V/screen", 1 / 2.f, 20);
		getParamQuantity(Y_SCALE_PARAM)->snapEnabled = true;
		configParam(Y_POS_PARAM, -10.f, 10.f, 0.f, "Ch 2 offset", " V");

		const float maxTime = -std::log2(5e1f);
		const float minTime = -std::log2(5e-3f);
		const float defaultTime = -std::log2(5e-1f);
		configParam(TIME_PARAM, maxTime, minTime, defaultTime, "Time", " ms/screen", 1 / 2.f, 1000);

		configSwitch(LISSAJOUS_PARAM, 0.f, 1.f, 0.f, "Display mode", {"Waveform", "X/Y"});
		configParam(THRESH_PARAM, -10.f, 10.f, 0.f, "Trigger threshold", " V");
		configSwitch(TRIG_PARAM, 0.f, 1.f, 1.f, "Trigger", {"Enabled", "Free run"});

		configInput(X_INPUT, "Ch 1");
		configInput(Y_INPUT, "Ch 2");
		configInput(TRIG_INPUT, "Trigger");
		configOutput(X_OUTPUT, "Ch 1 pass-through");
		configOutput(Y_OUTPUT, "Ch 2 pass-through");

		onReset();
	}

	void onReset() override {
		for (int i = 0; i < BUFFER_SIZE; i++) {
			for (int w = 0; w < 2; w++) {
				for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
					pointBuffer[i][w][c] = Point();
				}
			}
		}
		for (int w = 0; w < 2; w++) {
			for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
				currentPoint[w][c] = Point();
			}
		}
		bufferIndex = BUFFER_SIZE;
		frameIndex = 0;
	}

	void process(const ProcessArgs& args) override {
		bool lissajous = isLissajous();
		lights[LISSAJOUS_LIGHT].setBrightness(lissajous ? 1.f : 0.f);

		bool triggerEnabled = isTriggerEnabled();
		lights[TRIG_LIGHT].setBrightness(triggerEnabled ? 1.f : 0.f);

		if (bufferIndex >= BUFFER_SIZE) {
			bool triggered = false;
			if (lissajous || !triggerEnabled) {
				triggered = true;
			}
			else {
				float trigThreshold = params[THRESH_PARAM].getValue();
				Input& trigInput = inputs[TRIG_INPUT].isConnected() ? inputs[TRIG_INPUT] : inputs[X_INPUT];
				int trigChannels = trigInput.getChannels();
				for (int c = 0; c < trigChannels; c++) {
					float trigVoltage = trigInput.getVoltage(c);
					float trigValue = rescale(trigVoltage, trigThreshold, trigThreshold + 0.001f, 0.f, 1.f);
					if (triggers[c].process(trigValue))
						triggered = true;
				}
			}

			if (triggered) {
				for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
					triggers[c].reset();
				}
				bufferIndex = 0;
				frameIndex = 0;
			}
		}

		channelsX = inputs[X_INPUT].getChannels();
		channelsY = inputs[Y_INPUT].getChannels();

		outputs[X_OUTPUT].setChannels(channelsX);
		outputs[X_OUTPUT].writeVoltages(inputs[X_INPUT].getVoltages());
		outputs[Y_OUTPUT].setChannels(channelsY);
		outputs[Y_OUTPUT].writeVoltages(inputs[Y_INPUT].getVoltages());

		if (bufferIndex < BUFFER_SIZE) {
			float deltaTime = dsp::exp2_taylor5(-params[TIME_PARAM].getValue()) / BUFFER_SIZE;
			int frameCount = std::max(1, (int) std::ceil(deltaTime * args.sampleRate));

			for (int c = 0; c < channelsX; c++) {
				float x = inputs[X_INPUT].getVoltage(c);
				currentPoint[0][c].min = std::min(currentPoint[0][c].min, x);
				currentPoint[0][c].max = std::max(currentPoint[0][c].max, x);
			}
			for (int c = 0; c < channelsY; c++) {
				float y = inputs[Y_INPUT].getVoltage(c);
				currentPoint[1][c].min = std::min(currentPoint[1][c].min, y);
				currentPoint[1][c].max = std::max(currentPoint[1][c].max, y);
			}

			if (++frameIndex >= frameCount) {
				frameIndex = 0;
				for (int w = 0; w < 2; w++) {
					for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
						pointBuffer[bufferIndex][w][c] = currentPoint[w][c];
						currentPoint[w][c] = Point();
					}
				}
				bufferIndex++;
			}
		}
	}

	bool isLissajous() {
		return params[LISSAJOUS_PARAM].getValue() > 0.f;
	}

	bool isTriggerEnabled() {
		return params[TRIG_PARAM].getValue() < 0.5f;
	}
};


FlutterScope::Point DEMO_POINT_BUFFER[BUFFER_SIZE];


static void initDemoPointBuffer() {
	static bool initialized = false;
	if (initialized)
		return;
	initialized = true;

	for (int i = 0; i < BUFFER_SIZE; i++) {
		float phase = float(i) / BUFFER_SIZE;
		FlutterScope::Point point;
		point.min = point.max = 4.f * std::sin(2.f * M_PI * phase * 2.f);
		DEMO_POINT_BUFFER[i] = point;
	}
}


struct FlutterScopeDisplay : LedDisplay {
	FlutterScope* module = NULL;
	ModuleWidget* moduleWidget = NULL;
	int statsFrame = 0;
	std::string fontPath = asset::system("res/fonts/ShareTechMono-Regular.ttf");

	struct Stats {
		float min = INFINITY;
		float max = -INFINITY;
	};

	Stats statsX;
	Stats statsY;

	FlutterScopeDisplay() {
		initDemoPointBuffer();
	}

	void calculateStats(Stats& stats, int wave, int channels) {
		if (!module) {
			stats.min = -5.f;
			stats.max = 5.f;
			return;
		}

		stats = Stats();
		for (int i = 0; i < BUFFER_SIZE; i++) {
			for (int c = 0; c < channels; c++) {
				FlutterScope::Point point = module->pointBuffer[i][wave][c];
				stats.max = std::fmax(stats.max, point.max);
				stats.min = std::fmin(stats.min, point.min);
			}
		}
	}

	void drawWave(const DrawArgs& args, int wave, int channel, float offset, float gain) {
		FlutterScope::Point pointBuffer[BUFFER_SIZE];
		for (int i = 0; i < BUFFER_SIZE; i++) {
			pointBuffer[i] = module ? module->pointBuffer[i][wave][channel] : DEMO_POINT_BUFFER[i];
		}

		nvgSave(args.vg);
		Rect b = box.zeroPos().shrink(Vec(0, 15));
		nvgScissor(args.vg, RECT_ARGS(b));
		nvgBeginPath(args.vg);

		for (int i = 0; i < BUFFER_SIZE; i++) {
			const FlutterScope::Point& point = pointBuffer[i];
			float max = std::isfinite(point.max) ? point.max : 0.f;

			Vec p;
			p.x = (float) i / (BUFFER_SIZE - 1);
			p.y = (max + offset) * gain * -0.5f + 0.5f;
			p = b.interpolate(p);
			p.y -= 1.f;
			if (i == 0)
				nvgMoveTo(args.vg, p.x, p.y);
			else
				nvgLineTo(args.vg, p.x, p.y);
		}
		for (int i = BUFFER_SIZE - 1; i >= 0; i--) {
			const FlutterScope::Point& point = pointBuffer[i];
			float min = std::isfinite(point.min) ? point.min : 0.f;

			Vec p;
			p.x = (float) i / (BUFFER_SIZE - 1);
			p.y = (min + offset) * gain * -0.5f + 0.5f;
			p = b.interpolate(p);
			p.y += 1.f;
			nvgLineTo(args.vg, p.x, p.y);
		}
		nvgClosePath(args.vg);
		nvgGlobalCompositeOperation(args.vg, NVG_LIGHTER);
		nvgFill(args.vg);
		nvgResetScissor(args.vg);
		nvgRestore(args.vg);
	}

	void drawLissajous(const DrawArgs& args, int channel, float offsetX, float gainX, float offsetY, float gainY) {
		if (!module)
			return;

		nvgSave(args.vg);
		Rect b = box.zeroPos().shrink(Vec(0, 15));
		nvgScissor(args.vg, RECT_ARGS(b));
		nvgBeginPath(args.vg);

		int bufferIndex = module->bufferIndex;
		bool moved = false;
		for (int i = 0; i < BUFFER_SIZE; i++) {
			const FlutterScope::Point& pointX = module->pointBuffer[(i + bufferIndex) % BUFFER_SIZE][0][channel];
			const FlutterScope::Point& pointY = module->pointBuffer[(i + bufferIndex) % BUFFER_SIZE][1][channel];
			float avgX = (pointX.min + pointX.max) / 2.f;
			float avgY = (pointY.min + pointY.max) / 2.f;
			if (!std::isfinite(avgX) || !std::isfinite(avgY))
				continue;

			Vec p;
			p.x = (avgX + offsetX) * gainX * 0.5f + 0.5f;
			p.y = (avgY + offsetY) * gainY * -0.5f + 0.5f;
			p = b.interpolate(p);
			if (!moved) {
				nvgMoveTo(args.vg, p.x, p.y);
				moved = true;
			}
			else {
				nvgLineTo(args.vg, p.x, p.y);
			}
		}

		nvgLineCap(args.vg, NVG_ROUND);
		nvgMiterLimit(args.vg, 2.f);
		nvgStrokeWidth(args.vg, 1.6f);
		nvgGlobalCompositeOperation(args.vg, NVG_LIGHTER);
		nvgStroke(args.vg);
		nvgResetScissor(args.vg);
		nvgRestore(args.vg);
	}

	void drawTriggerLine(const DrawArgs& args, float value) {
		if (module && !module->isTriggerEnabled())
			return;

		Rect b = Rect(Vec(0, 15), box.size.minus(Vec(0, 30)));
		nvgScissor(args.vg, RECT_ARGS(b));

		value = value / 2.f + 0.5f;
		Vec p = Vec(box.size.x, b.pos.y + b.size.y * (1.f - value));

		nvgStrokeColor(args.vg, nvgRGBA(255, 255, 255, 42));
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, 0.f, p.y);
		nvgLineTo(args.vg, p.x - 10.f, p.y);
		nvgStroke(args.vg);

		nvgFillColor(args.vg, nvgRGBA(255, 255, 255, 120));
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, p.x - 2.f, p.y - 4.f);
		nvgLineTo(args.vg, p.x - 8.f, p.y - 4.f);
		nvgLineTo(args.vg, p.x - 12.f, p.y);
		nvgLineTo(args.vg, p.x - 8.f, p.y + 4.f);
		nvgLineTo(args.vg, p.x - 2.f, p.y + 4.f);
		nvgClosePath(args.vg);
		nvgFill(args.vg);
		nvgResetScissor(args.vg);
	}

	void drawStats(const DrawArgs& args, Vec pos, const char* title, const Stats& stats, NVGcolor color) {
		std::shared_ptr<Font> font = APP->window->loadFont(fontPath);
		if (!font)
			return;

		nvgFontFaceId(args.vg, font->handle);
		nvgFontSize(args.vg, 11.f);
		nvgTextLetterSpacing(args.vg, 0.f);
		nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);

		nvgFillColor(args.vg, color);
		nvgText(args.vg, pos.x, pos.y, title, NULL);

		nvgFillColor(args.vg, nvgRGBA(235, 238, 232, 170));
		float pp = stats.max - stats.min;
		std::string text = isNear(pp, 0.f, 100.f) ? string::f("pp %5.2f", pp) : "pp  ---";
		nvgText(args.vg, pos.x + 24.f, pos.y, text.c_str(), NULL);
		text = isNear(stats.max, 0.f, 100.f) ? string::f("hi %5.2f", stats.max) : "hi  ---";
		nvgText(args.vg, pos.x + 88.f, pos.y, text.c_str(), NULL);
		text = isNear(stats.min, 0.f, 100.f) ? string::f("lo %5.2f", stats.min) : "lo  ---";
		nvgText(args.vg, pos.x + 150.f, pos.y, text.c_str(), NULL);
	}

	void drawBackground(const DrawArgs& args) {
		Rect b = box.zeroPos().shrink(Vec(0, 15));

		nvgFillColor(args.vg, nvgRGB(10, 17, 19));
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 4.f);
		nvgFill(args.vg);

		nvgStrokeColor(args.vg, nvgRGBA(210, 219, 205, 22));
		for (int i = 0; i < 7; i++) {
			float t = float(i) / 6.f;
			Vec h0 = b.interpolate(Vec(0.f, t));
			Vec h1 = b.interpolate(Vec(1.f, t));
			nvgBeginPath(args.vg);
			nvgMoveTo(args.vg, VEC_ARGS(h0));
			nvgLineTo(args.vg, VEC_ARGS(h1));
			nvgStroke(args.vg);
		}
		for (int i = 0; i < 9; i++) {
			float t = float(i) / 8.f;
			Vec v0 = b.interpolate(Vec(t, 0.f));
			Vec v1 = b.interpolate(Vec(t, 1.f));
			nvgBeginPath(args.vg);
			nvgMoveTo(args.vg, VEC_ARGS(v0));
			nvgLineTo(args.vg, VEC_ARGS(v1));
			nvgStroke(args.vg);
		}

		nvgStrokeColor(args.vg, nvgRGBA(210, 219, 205, 52));
		Vec z0 = b.interpolate(Vec(0.f, 0.5f));
		Vec z1 = b.interpolate(Vec(1.f, 0.5f));
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, VEC_ARGS(z0));
		nvgLineTo(args.vg, VEC_ARGS(z1));
		nvgStroke(args.vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1)
			return;

		static const NVGcolor ch1Color = nvgRGBA(76, 218, 196, 142);
		static const NVGcolor ch2Color = nvgRGBA(255, 116, 172, 130);
		static const NVGcolor xyColor = nvgRGBA(198, 238, 82, 180);

		drawBackground(args);

		float gainX = module ? module->params[FlutterScope::X_SCALE_PARAM].getValue() : 0.f;
		gainX = std::pow(2.f, std::round(gainX)) / 10.f;
		float gainY = module ? module->params[FlutterScope::Y_SCALE_PARAM].getValue() : 0.f;
		gainY = std::pow(2.f, std::round(gainY)) / 10.f;
		float offsetX = module ? module->params[FlutterScope::X_POS_PARAM].getValue() : 5.f;
		float offsetY = module ? module->params[FlutterScope::Y_POS_PARAM].getValue() : -5.f;

		int channelsX = module ? module->channelsX : 1;
		int channelsY = module ? module->channelsY : 1;

		if (module && module->isLissajous()) {
			int lissajousChannels = std::min(channelsX, channelsY);
			nvgStrokeColor(args.vg, xyColor);
			for (int c = 0; c < lissajousChannels; c++) {
				drawLissajous(args, c, offsetX, gainX, offsetY, gainY);
			}
		}
		else {
			nvgFillColor(args.vg, ch2Color);
			for (int c = 0; c < channelsY; c++) {
				drawWave(args, 1, c, offsetY, gainY);
			}

			nvgFillColor(args.vg, ch1Color);
			for (int c = 0; c < channelsX; c++) {
				drawWave(args, 0, c, offsetX, gainX);
			}

			float trigThreshold = module ? module->params[FlutterScope::THRESH_PARAM].getValue() : 0.f;
			trigThreshold = (trigThreshold + offsetX) * gainX;
			drawTriggerLine(args, trigThreshold);
		}

		if (statsFrame == 0) {
			calculateStats(statsX, 0, channelsX);
			calculateStats(statsY, 1, channelsY);
		}
		statsFrame = (statsFrame + 1) % 4;

		drawStats(args, Vec(6.f, 12.f), "CH1", statsX, ch1Color);
		drawStats(args, Vec(6.f, box.size.y - 4.f), "CH2", statsY, ch2Color);
	}
};


struct FlutterScopeLabels : TransparentWidget {
	std::string fontPath = asset::system("res/fonts/Nunito-Bold.ttf");

	void draw(const DrawArgs& args) override {
		std::shared_ptr<Font> font = APP->window->loadFont(fontPath);
		if (!font)
			return;

		nvgFontFaceId(args.vg, font->handle);
		nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgTextLetterSpacing(args.vg, 0.f);

		nvgFontSize(args.vg, 9.f);
		nvgFillColor(args.vg, nvgRGB(226, 229, 219));
		nvgText(args.vg, mm2px(33.02f), mm2px(8.1f), "Flutter Scope", NULL);

		nvgFontSize(args.vg, 6.5f);
		nvgFillColor(args.vg, nvgRGBA(226, 229, 219, 170));
		nvgText(args.vg, mm2px(8.64f), mm2px(75.2f), "XY", NULL);
		nvgText(args.vg, mm2px(24.90f), mm2px(75.2f), "CH1 G", NULL);
		nvgText(args.vg, mm2px(41.15f), mm2px(75.2f), "CH2 G", NULL);
		nvgText(args.vg, mm2px(57.40f), mm2px(75.2f), "TRIG", NULL);
		nvgText(args.vg, mm2px(8.64f), mm2px(91.7f), "TIME", NULL);
		nvgText(args.vg, mm2px(24.90f), mm2px(91.7f), "CH1 Y", NULL);
		nvgText(args.vg, mm2px(41.15f), mm2px(91.7f), "CH2 Y", NULL);
		nvgText(args.vg, mm2px(57.40f), mm2px(91.7f), "LEVEL", NULL);

		nvgFillColor(args.vg, nvgRGBA(76, 218, 196, 210));
		nvgText(args.vg, mm2px(8.64f), mm2px(106.5f), "IN 1", NULL);
		nvgText(args.vg, mm2px(20.83f), mm2px(106.5f), "OUT 1", NULL);

		nvgFillColor(args.vg, nvgRGBA(255, 116, 172, 210));
		nvgText(args.vg, mm2px(33.02f), mm2px(106.5f), "IN 2", NULL);
		nvgText(args.vg, mm2px(45.21f), mm2px(106.5f), "OUT 2", NULL);

		nvgFillColor(args.vg, nvgRGBA(226, 229, 219, 170));
		nvgText(args.vg, mm2px(57.40f), mm2px(106.5f), "TRIG", NULL);
	}
};


struct FlutterScopeWidget : ModuleWidget {
	FlutterScopeWidget(FlutterScope* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/FlutterScope.svg"), asset::plugin(pluginInstance, "res/FlutterScope-dark.svg")));

		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		FlutterScopeDisplay* display = createWidget<FlutterScopeDisplay>(mm2px(Vec(4.0, 13.0)));
		display->box.size = mm2px(Vec(58.04, 55.8));
		display->module = module;
		display->moduleWidget = this;
		addChild(display);

		FlutterScopeLabels* labels = createWidget<FlutterScopeLabels>(Vec(0, 0));
		labels->box.size = box.size;
		addChild(labels);

		addParam(createLightParamCentered<VCVLightLatch<MediumSimpleLight<WhiteLight>>>(mm2px(Vec(8.64, 80.60)), module, FlutterScope::LISSAJOUS_PARAM, FlutterScope::LISSAJOUS_LIGHT));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(24.90, 80.55)), module, FlutterScope::X_SCALE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(41.15, 80.55)), module, FlutterScope::Y_SCALE_PARAM));
		addParam(createLightParamCentered<VCVLightLatch<MediumSimpleLight<WhiteLight>>>(mm2px(Vec(57.40, 80.52)), module, FlutterScope::TRIG_PARAM, FlutterScope::TRIG_LIGHT));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(8.64, 96.82)), module, FlutterScope::TIME_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(24.90, 96.79)), module, FlutterScope::X_POS_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(41.15, 96.82)), module, FlutterScope::Y_POS_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(57.40, 96.82)), module, FlutterScope::THRESH_PARAM));

		addInput(createInputCentered<ThemedPJ301MPort>(mm2px(Vec(8.64, 113.12)), module, FlutterScope::X_INPUT));
		addOutput(createOutputCentered<ThemedPJ301MPort>(mm2px(Vec(20.83, 113.12)), module, FlutterScope::X_OUTPUT));
		addInput(createInputCentered<ThemedPJ301MPort>(mm2px(Vec(33.02, 113.12)), module, FlutterScope::Y_INPUT));
		addOutput(createOutputCentered<ThemedPJ301MPort>(mm2px(Vec(45.21, 113.12)), module, FlutterScope::Y_OUTPUT));
		addInput(createInputCentered<ThemedPJ301MPort>(mm2px(Vec(57.40, 113.12)), module, FlutterScope::TRIG_INPUT));
	}
};


Model* modelFlutterScope = createModel<FlutterScope, FlutterScopeWidget>("FlutterScope");
