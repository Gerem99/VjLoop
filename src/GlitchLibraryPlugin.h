#pragma once

#ifdef NO
#undef NO
#endif

#include "LoopPlugin.h"
#include "ofxGui.h"
#include "ofxCv.h"
#include "SafePostGlitch.h"
#include "ofxSyphon.h"
#include "MacHelper.h"

class GlitchLibraryPlugin : public LoopPlugin {
public:
    GlitchLibraryPlugin();
    ~GlitchLibraryPlugin();

    void setup(int width, int height) override;
    void update(InputManager& inputManager) override;
    void draw(ofFbo& renderTarget, InputManager& inputManager) override;
    ofParameterGroup& getParameters() override;
    void drawPreview(float x, float y, float w, float h, InputManager& inputManager) override;

    bool loadVideo(string path) override;

protected:
    // FBOs
    ofFbo combinedInputFbo;

    // Sources removed (managed by InputManager)

    // OpenCV for Reactive Mode
    ofxCv::ContourFinder contourFinder;
    
    // PostGlitch
    std::unique_ptr<SafePostGlitch> postGlitch;

    // Parameter Groups
    ofParameterGroup allParameters;
    ofParameterGroup mixerGroup;
    ofParameterGroup reactiveGroup;
    ofParameterGroup masterChaosGroup;
    ofParameterGroup colorGlitchGroup;
    ofParameterGroup slicerGroup;
    ofParameterGroup slitscanGroup; // Combined with slicer in GUI but separate in ofApp.h
    ofParameterGroup v002Group;
    ofParameterGroup fboGlitchGroup;
    ofParameterGroup syphonGroup;

    // Mixer Parameters
    ofParameter<bool> fileToggle;
    ofParameter<float> fileOp;
    ofParameter<bool> camToggle;
    ofParameter<float> camOp;
    ofParameter<int> camIndex;
    ofParameter<float> glitchAmount;
    ofParameter<bool> reactiveMode;

    // Reactive parameters
    ofParameter<float> motionThreshold;
    ofParameter<bool> showDebug;
    ofParameter<float> ultraLowThreshold;
    ofParameter<float> lowThreshold;
    ofParameter<float> medThreshold;
    ofParameter<float> highThreshold;
    ofParameter<float> extremeThreshold;
    ofParameter<bool> enableMask;
    ofParameter<bool> maskMotionOnly;

    // Master Chaos
    ofParameter<float> glitchChaos;
    
    std::shared_ptr<ofVideoPlayer> localVidPlayer;
    void onFilePathChanged(string& path);
    void onFilePathTriggered();

    // Reactive Color Toggles
    ofParameter<bool> lowRedRaise;
    ofParameter<bool> lowGreenRaise;
    ofParameter<bool> lowBlueRaise;
    ofParameter<bool> medRedInvert;
    ofParameter<bool> medGreenInvert;
    ofParameter<bool> medBlueInvert;
    ofParameter<float> contrastIntensity;

    // Slicer Speed & Warp Controls
    ofParameter<float> slideSpeed;
    ofParameter<float> slicerTimewarp;

    // Temporal Slitscan Controls
    ofParameter<bool> enableTemporalSlitscan;
    ofParameter<int> slitscanDelay;
    ofParameter<int> sliceHeight;

    // v002 Glitch Analog Controls
    ofParameter<bool> enableV002;
    ofParameter<float> v002Bars;
    ofParameter<float> v002Distortion;
    ofParameter<int> v002Resolution;
    ofParameter<float> v002Vsync;
    ofParameter<float> v002Hsync;

    // FBO Glitch Controls
    ofParameter<bool> enableFboGlitch;
    ofParameter<int> fboJpegQuality;
    ofParameter<float> fboJpegCorruption;
    ofParameter<int> fboJpegOffset;
    ofParameter<bool> enableMeshGlitch;
    ofParameter<float> meshDisplace;
    ofParameter<float> meshNoiseSpeed;
    ofParameter<float> meshNoiseScale;

    // Syphon settings parameters removed (managed by InputManager)

    // input cycling index removed (managed by InputManager)

    ofShader v002Shader;
    ofShader maskShader;
    ofFbo processedFbo;
    ofFbo maskedFbo;
    ofFbo cleanInputFbo;
    ofFbo finalFbo;
    ofFbo glitchProcFbo; // Half-res scratch buffer for the FBO Glitch JPEG pass
    // ofFbo syphonOutputFbo; // Removed per requirements
    ofTexture noiseTexture;
    ofTexture motionMaskTex;
    ofTexture fboJpegTexture;
    ofPixels motionMaskPixels;
    ofBuffer fboJpegBuffer;

    // Mesh Grid Geometry
    ofMesh gridMesh;
    ofMesh displacedMesh;
    const int gridCols = 40;
    const int gridRows = 30;

    vector<ofFbo> slitscanBuffer;
    int slitscanBufferIndex = 0;
    const int maxSlitscanHistory = 60;

    ofPixels prevGrayPixels;
    ofPixels fboPixels;
    ofPixels lowResPixels;
    ofPixels currentGray;

    float smoothedAmount = 0.0f;
    bool fileNeedsInit = false;
    bool currentFxStates[14] = {false, false, false, false, false, false, false, false, false, false, false, false, false, false};
};
