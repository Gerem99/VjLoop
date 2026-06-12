#pragma once

#include "LoopPlugin.h"
#include <algorithm>
#include <vector>

class TextGeneratorPlugin : public LoopPlugin {
public:
    TextGeneratorPlugin();
    ~TextGeneratorPlugin();

    void setup(int width, int height) override;
    void update(InputManager& inputManager) override;
    void draw(ofFbo& renderTarget, InputManager& inputManager) override;
    ofParameterGroup& getParameters() override;
    void drawPreview(float x, float y, float w, float h, InputManager& inputManager) override;

    void keyPressed(int key) override;

protected:
    void loadFont(int index);
    void updateScrambleState();
    void drawCustomText(ofTrueTypeFont& font, const string& text, float letterSpacing, bool wave, float waveFreq, float waveAmp, bool glow, int glowDistance, int outlineThickness, int alignment);

    ofParameterGroup params;
    ofParameter<string> liveTextInput{"Text Input", "Type here..."};
    ofParameter<ofColor> colorPicker{"Text Color", ofColor(255), ofColor(0), ofColor(255)};
    ofParameter<int> fontSizeSlider{"Font Size", 48, 10, 300};
    ofParameter<float> scaleSlider{"Scale", 1.0f, 0.1f, 10.0f};
    ofParameter<float> speedSlider{"Scroll Speed", 0.0f, 0.0f, 20.0f};
    ofParameter<int> posXSlider{"Pos X", 960, 0, 1920};
    ofParameter<int> posYSlider{"Pos Y", 540, 0, 1080};
    
    ofParameter<bool> bAutoScramble{"Auto Scramble", false};
    ofParameter<float> scrambleSpeed{"Scramble Speed", 1.0f, 0.1f, 10.0f};
    
    ofParameter<int> fontIndexSlider{"Font Index", 0, 0, 100};
    ofParameter<int> alignmentSlider{"Alignment", 1, 0, 2};
    ofParameter<float> letterSpacingSlider{"Letter Spacing", 1.0f, 0.5f, 3.0f};
    ofParameter<int> outlineThicknessSlider{"Outline Thickness", 0, 0, 3};
    
    ofParameter<bool> bWaveEffect{"Wave Motion", false};
    ofParameter<float> waveFreqSlider{"Wave Freq", 2.0f, 0.1f, 10.0f};
    ofParameter<float> waveAmpSlider{"Wave Amp", 10.0f, 0.0f, 100.0f};
    
    ofParameter<bool> bGlowEffect{"Glow Effect", false};
    ofParameter<int> glowDistanceSlider{"Glow Distance", 5, 1, 20};
    
    ofParameter<bool> bTrailEffect{"Trail Effect", true};
    ofParameter<int> trailAmount{"Trail Amount", 230, 0, 255};
    
    ofParameter<bool> bAsciiMode{"ASCII Mode", false};
    ofParameter<int> asciiResolution{"ASCII Resolution", 10, 4, 30};

    // Internal state
    string originalText;
    string currentText;
    ofTrueTypeFont font;
    vector<string> systemFonts;
    int currentFontIndex;
    
    ofFbo trailFbo;
    ofFbo prevFbo;
    
    int canvasWidth, canvasHeight;
    float scrollOffset = 0.0f;

    // Debouncing state
    int lastFontIndex = -1;
    float lastFontIndexChangeTime = 0;
    int pendingFontIndex = -1;
    int lastLoadedFontSize = -1;
    float lastFontSizeChangeTime = 0;
    int pendingFontSize = -1;
};
