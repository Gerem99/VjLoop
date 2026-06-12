#pragma once

#include "ofMain.h"
#include "ofxGui.h"

class SystemManager {
public:
    void setup();
    void drawGui();

    ofParameter<void> globalClear{"Global Clear"};
    ofParameter<bool> globalStop{"Global Stop", false};

    ofParameterGroup& getParameters();

private:
    ofxPanel gui;
    ofParameterGroup params;
};
