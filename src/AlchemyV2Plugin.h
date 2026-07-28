// AlchemyV2Plugin - the classic-Alchemy vector engine (alchemycld port)
// wrapped as a VjLoop plugin. Retained vector shapes, create/affect
// modules, transparent canvas for compositing.
#pragma once

#include "LoopPlugin.h"
#include "AlcCanvas.h"
#include "AlcModule.h"
#include "CreateModules.h"
#include "AffectModules.h"

class AlchemyV2Plugin : public LoopPlugin {
public:
    AlchemyV2Plugin();

    void setup(int width, int height) override;
    void update(InputManager& inputManager) override;
    void draw(ofFbo& renderTarget, InputManager& inputManager) override;
    ofParameterGroup& getParameters() override;
    void drawPreview(float x, float y, float w, float h, InputManager& inputManager) override;

    void keyPressed(int key) override;
    void keyReleased(int key) override;
    void mousePressed(int x, int y, int button) override;
    void mouseDragged(int x, int y, int button) override;
    void mouseMoved(int x, int y) override;
    void mouseReleased(int x, int y, int button) override;

    AlcCanvas canvas;

private:
    std::vector<std::shared_ptr<AlcModule>> creates;
    std::vector<std::shared_ptr<AlcModule>> affects;
    std::vector<bool> affectActive;
    std::vector<bool> createSetupDone;
    std::vector<bool> affectSetupDone;
    int activeCreate = 0;

    ofParameterGroup params;
    ofParameter<int> createSelector{"Create Module", 0, 0, 9};
    ofParameter<ofColor> fgColor{"Color", ofColor::white, ofColor(0, 0, 0), ofColor(255, 255, 255)};
    ofParameter<int> alphaParam{"Alpha", 255, 0, 255};
    ofParameter<float> lineWidthParam{"Line Width", 2.0f, 0.5f, 100.0f};
    ofParameter<bool> solidFill{"Solid Fill", false};
    ofParameter<bool> doCycleColor{"Cycle Color", false};
    ofParameter<float> cycleSpeed{"Cycle Speed", 0.5f, 0.0f, 5.0f};
    ofParameter<ofColor> bgColorParam{"BG Color", ofColor::black, ofColor(0, 0, 0), ofColor(255, 255, 255)};
    ofParameter<int> bgAlphaParam{"BG Alpha", 0, 0, 255};
    ofParameterGroup affectToggles;

    float hueValue = 0.0f;
    glm::vec2 mapToCanvas(int x, int y);
    void applyAffects();
    void selectCreate(int index);
    void syncAffectToggles();
    void clearCanvas();
    bool colorSwitcherOn();
};
