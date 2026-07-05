#pragma once

#include "LoopPlugin.h"
#include "ofxOsc.h"
#include "MacHelper.h"

// ==============================================================
// INPUT HUB: Handles Webcam (Integrated into Plugin)
// ==============================================================
class RuttEtraPlugin : public LoopPlugin {
public:
    RuttEtraPlugin();
    ~RuttEtraPlugin();

    void setup(int width, int height) override;
    void update(InputManager& inputManager) override;
    void draw(ofFbo& renderTarget, InputManager& inputManager) override;
    ofParameterGroup& getParameters() override;
    void drawPreview(float x, float y, float w, float h, InputManager& inputManager) override;

    bool loadVideo(string path) override {
        filePath = path;
        inputSource = 1;
        return true;
    }

protected:
    std::shared_ptr<ofVideoPlayer> localVidPlayer;
    void onFilePathChanged(string& path);
    void onFilePathTriggered();

    // inputHub removed (managed by InputManager)
    
    // Rutt-Etra Engine
    ofMesh mesh;
    ofShader ruttEtraShader;
    ofEasyCam cam;
    ofFbo outputFbo; // Cached render so drawPreview() doesn't re-run the mesh/shader pass
    
    ofParameterGroup params;
    ofParameter<float> zDepth{"Z-Depth", 50.0f, 0.0f, 200.0f};
    ofParameter<float> yDisplacement{"Y-Displacement", 30.0f, -150.0f, 150.0f};
    ofParameter<float> lineWidth{"Line Width", 1.5f, 1.0f, 10.0f};
    ofParameter<int> drawMode{"Draw Mode", 0, 0, 4};
    ofParameter<int> resolutionX{"Resolution X", 100, 10, 300};
    ofParameter<int> resolutionY{"Resolution Y", 100, 10, 300};
    ofParameter<int> displaceMode{"Displace Mode", 0, 0, 3};
    ofParameter<float> vertexSmoothing{"Vertex Smooth", 0.0f, 0.0f, 10.0f};
    ofParameter<float> camDistance{"Cam Distance", 1000.0f, 10.0f, 3000.0f};
    ofParameter<int> camIndex{"Cam Index", 0, 0, 4};
    ofParameter<ofVec3f> lfoSpeed{"LFO Speed", ofVec3f(0), ofVec3f(0), ofVec3f(5)};
    ofParameter<ofVec3f> lfoAmp{"LFO Amp", ofVec3f(0), ofVec3f(0), ofVec3f(180)};
    ofParameter<ofVec3f> rotation{"Rotation", ofVec3f(0), ofVec3f(-180), ofVec3f(180)};

    // OSC receiver
    ofxOscReceiver oscReceiver;
    void updateParameter(ofParameterGroup& group, const std::string& name, const std::string& valueStr);
    
    int canvasWidth, canvasHeight;
};
