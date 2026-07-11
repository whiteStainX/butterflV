#include "plugin.hpp"


Plugin* pluginInstance;


void init(Plugin* p) {
	pluginInstance = p;

	// Register module models here as they are added, e.g.
	// p->addModel(modelExample);
}

