#pragma once

#include "LoopPlugin.h"
#include "AlchemyBrushes.h"

class AlchemyPlugin : public LoopPlugin {
public:
    AlchemyPlugin();
    ~AlchemyPlugin();

    void setup(int width, int height) override;
    void update(InputManager& inputManager) override;
    void draw(ofFbo& renderTarget, InputManager& inputManager) override;
    ofParameterGroup& getParameters() override;
    void drawPreview(float x, float y, float w, float h, InputManager& inputManager) override;

    // Input events
    void keyPressed(int key) override;
    void mousePressed(int x, int y, int button) override;
    void mouseDragged(int x, int y, int button) override;
    void mouseReleased(int x, int y, int button) override;

protected:
    ofFbo canvas;
    int canvasWidth, canvasHeight;
    
    ofParameterGroup params;
    ofParameter<bool> doMirrorH{"Mirror H", false};
    ofParameter<bool> doMirrorV{"Mirror V", false};
    ofParameter<bool> doCycleColor{"Cycle Color", false};
    ofParameter<float> cycleSpeed{"Cycle Speed", 0.5f, 0.0f, 5.0f};
    ofParameter<float> brushSensitivity{"Brush Sens", 1.0f, 0.1f, 20.0f};
    ofParameter<float> spatterSize{"Spatter Size", 10.0f, 0.0f, 50.0f};
    ofParameter<float> alphaSlider{"Alpha", 255.0f, 0.0f, 255.0f};
    ofParameter<int> brushSelector{"Brush Type", 0, 0, 7};
    ofParameter<int> blendModeSelector{"Blend Mode", 0, 0, 3};
    ofParameter<ofColor> colorPicker{"Brush Color", ofColor(255), ofColor(0), ofColor(255)};

    ofPoint lastMousePoint_main, lastMousePoint_mirrorH, lastMousePoint_mirrorV, lastMousePoint_mirrorHV;
    float hueValue = 0.0f;
    
    shared_ptr<Brush> activeBrush;
    vector<shared_ptr<Brush>> availableBrushes;
    shared_ptr<RibbonBrush> ribbonBrush; // kept alive/ticked even when not the active brush so strands finish settling
    shared_ptr<CascadeBrush> cascadeBrush; // same deal - cards keep tumbling/bouncing even if you switch brushes
    shared_ptr<DripBrush> dripBrush; // same deal - drips keep falling/fading even if you switch brushes
};
