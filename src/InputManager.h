#pragma once

#include "ofMain.h"
#include "ofxGui.h"
#include "ofxSyphon.h"

class InputManager {
public:
    void setup();
    void update();
    void drawGui();

    ofTexture& getCameraTexture();
    ofTexture& getSyphonTexture();
    ofTexture& getVideoTexture();

    ofParameterGroup& getParameters();

    bool isCameraActive() { return camToggle; }
    bool isSyphonActive() { return syphonToggle; }
    bool isVideoActive() { return videoToggle; }

    void loadVideo(string path);

private:
    // Sources
    ofVideoGrabber vidGrabber;
    ofVideoPlayer videoPlayer;
    ofxSyphonClient syphonClient;
    ofxSyphonServerDirectory syphonDir;
    ofFbo syphonFbo;

    // GUI
    ofxPanel gui;
    ofParameterGroup params;
    ofParameter<bool> camToggle{"Enable Camera", false};
    ofParameter<int> camDeviceIndex{"Camera Device", 0};
    
    ofParameter<bool> syphonToggle{"Enable Syphon In", false};
    ofParameter<int> syphonServerIndex{"Syphon Server", 0};

    ofParameter<bool> videoToggle{"Enable Video", false};
    ofParameter<string> currentVideoPath{"Video Path", ""};
    ofParameter<void> videoPathTrigger{"Select Video File"};
    
    void onCamDeviceChanged(int& index);
    void onVideoPathChanged(string& path);
    void onVideoPathTriggered();
};
