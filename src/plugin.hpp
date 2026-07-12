#pragma once

#include <rack.hpp>


using namespace rack;


extern Plugin* pluginInstance;

extern Model* modelVScope;
extern Model* modelVPadMix;


// butterflV component wrappers.
// These intentionally mirror Rack's stock component structure while loading
// project-local SVGs, so we can tune the visuals without editing Rack assets.
struct ButterRoundBlackKnob : app::SvgKnob {
	widget::SvgWidget* bg;

	ButterRoundBlackKnob() {
		minAngle = -0.83 * M_PI;
		maxAngle = 0.83 * M_PI;

		bg = new widget::SvgWidget;
		fb->addChildBelow(bg, tw);

		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterRoundBlackKnob.svg")));
		bg->setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterRoundBlackKnob_bg.svg")));
	}
};


struct ButterPJ301MPort : app::SvgPort {
	ButterPJ301MPort() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterPJ301M.svg")));
	}
};


struct ButterScrewBlack : app::SvgScrew {
	ButterScrewBlack() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterScrewBlack.svg")));
	}
};


struct ButterVCVButton : app::SvgSwitch {
	ButterVCVButton() {
		momentary = true;
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/ButterVCVButton_0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/ButterVCVButton_1.svg")));
	}
};


template <typename TLight = WhiteLight>
struct ButterVCVLightLatch : LightButton<ButterVCVButton, TLight> {
	ButterVCVLightLatch() {
		this->momentary = false;
		this->latch = true;
	}
};
