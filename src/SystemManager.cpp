#include "SystemManager.h"

void SystemManager::setup() {
    params.setName("SYSTEM");
    params.add(globalClear);
    params.add(globalStop);

    gui.setup(params, "settings_system.xml", 1080, 80);
}

void SystemManager::drawGui() {
    gui.draw();
}

ofParameterGroup& SystemManager::getParameters() {
    return params;
}
