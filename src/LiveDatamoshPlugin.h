#pragma once

#ifdef NO
#undef NO
#endif

#include "LoopPlugin.h"
#include "ofxCv.h"
#include "ofxSyphon.h"
#include "MacHelper.h"

class LiveDatamoshPlugin : public LoopPlugin {
public:
    LiveDatamoshPlugin();
    ~LiveDatamoshPlugin();

    void setup(int width, int height) override;
    void update(InputManager& inputManager) override;
    void draw(ofFbo& renderTarget, InputManager& inputManager) override;
    ofParameterGroup& getParameters() override;
    void drawPreview(float x, float y, float w, float h, InputManager& inputManager) override;

    bool loadVideo(string path) override;

protected:
    void processDatamosh(ofTexture& sourceA, ofTexture& sourceB);
    void pixelSort(cv::Mat& mat);
    // updateSources removed (managed by InputManager)

    // CV / Mosh Logic
    ofxCv::FlowFarneback flow;
    cv::Mat prevFrame, accumulatedMat;
    ofTexture moshedTexture;

    // Sources removed (managed by InputManager)

    // Parameters
    ofParameterGroup params;
    
    ofParameter<bool> doMosh{"Datamosh", false};
    ofParameter<float> moshStrength{"Mosh Strength", 1.0f, 0.0f, 10.0f};
    ofParameter<float> feedback{"Feedback", 0.9f, 0.0f, 1.0f};
    ofParameter<float> mixAB{"Mix A/B", 0.5f, 0.0f, 1.0f};
    
    ofParameter<bool> doInvert{"Invert", false};
    ofParameter<bool> doThreshold{"Threshold", false};
    ofParameter<bool> doPixelate{"Pixelate", false};
    ofParameter<bool> doPosterize{"Posterize", false};
    ofParameter<bool> doEdges{"Edges", false};
    ofParameter<bool> doPixelSort{"Pixel Sort", false};
    
    ofParameter<float> effectParam{"Effect Param", 0.5f, 0.0f, 1.0f};
    ofParameter<int> pixelateSize{"Pixelate Size", 8, 1, 64};
    ofParameter<int> posterizeLevels{"Posterize Levels", 4, 2, 32};
    ofParameter<float> sortThreshold{"Sort Threshold", 0.5f, 0.0f, 1.0f};
    ofParameter<int> sortDir{"Sort Dir", 0, 0, 1};
    ofParameter<int> processingScale{"Processing Scale", 1, 1, 4};
    
    ofParameter<int> sourceSelectA{"Source A", 0, 0, 2}; // 0: Cam, 1: File, 2: Syphon
    ofParameter<int> sourceSelectB{"Source B", 1, 0, 2};
    
    ofParameter<string> filePathA{"File A", ""};
    ofParameter<void> filePathATrigger{"Select File A"};
    ofParameter<string> filePathB{"File B", ""};
    ofParameter<void> filePathBTrigger{"Select File B"};

    std::shared_ptr<ofVideoPlayer> vidPlayerA, vidPlayerB;
    void onFilePathAChanged(string& path);
    void onFilePathATriggered();
    void onFilePathBChanged(string& path);
    void onFilePathBTriggered();

    int canvasWidth, canvasHeight;
};
