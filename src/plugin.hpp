#pragma once

#include <rack.hpp>


using namespace rack;


extern Plugin* pluginInstance;

extern Model* modelVScope;


struct ButterKnob : RoundKnob {
	ButterKnob() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterKnob.svg")));
		bg->setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterKnob_bg.svg")));
	}
};


struct ButterPort : app::SvgPort {
	ButterPort() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterPort.svg")));
	}
};


struct ButterScrew : app::SvgScrew {
	ButterScrew() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/ButterScrew.svg")));
	}
};
