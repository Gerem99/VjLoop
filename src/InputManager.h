#pragma once

#include "ofMain.h"
#include "ofxGui.h"
#include "ofxSyphon.h"

class InputManager {
public:
    void setup();
    void update();
    void drawGui();

    bool active = true;

    ofTexture& getCameraTexture();
    ofTexture& getSyphonTexture();
    ofTexture& getVideoTexture();

    ofParameterGroup& getParameters();

    bool isCameraActive() { return overrideTex != nullptr ? true : camToggle.get(); }
    bool isSyphonActive() { return overrideTex != nullptr ? true : syphonToggle.get(); }
    bool isVideoActive() { return overrideTex != nullptr ? true : videoToggle.get(); }

    void loadVideo(string path);

    ofTexture* overrideTex = nullptr;
    void setOverrideTexture(ofTexture* tex) { overrideTex = tex; }
    void clearOverrideTexture() { overrideTex = nullptr; }
    
    void setCameraActive(bool active) { camToggle.set(active); }
    bool isCameraToggleOn() { return camToggle.get(); }
    
    void setSyphonActive(bool active) { syphonToggle.set(active); }
    bool isSyphonToggleOn() { return syphonToggle.get(); }
    
    void setVideoActive(bool active) { videoToggle.set(active); }
    bool isVideoToggleOn() { return videoToggle.get(); }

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
    
    std::string lastSyphonServerName = "";
    
    void onCamDeviceChanged(int& index);
    void onVideoPathChanged(string& path);
    void onVideoPathTriggered();
};
