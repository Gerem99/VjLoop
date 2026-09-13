#include "InputManager.h"
#include "MacHelper.h"

void InputManager::setup() {
    params.setName("GLOBAL INPUTS");
    params.add(camToggle);
    params.add(camDeviceIndex);
    params.add(syphonToggle);
    params.add(syphonServerIndex);
    params.add(videoToggle);
    params.add(currentVideoPath);
    params.add(videoPathTrigger);

    gui.setup(params, "settings_inputs.xml", 1350, 80); // Positioned to the right of System GUI

    // Initialize Camera
    vidGrabber.setDesiredFrameRate(30);
    vidGrabber.setDeviceID(camDeviceIndex);
    vidGrabber.setup(640, 480);

    // Initialize Syphon
    syphonDir.setup();
    syphonClient.setup();
    syphonFbo.allocate(1280, 720, GL_RGB);
    syphonFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    
    camDeviceIndex.addListener(this, &InputManager::onCamDeviceChanged);
    currentVideoPath.addListener(this, &InputManager::onVideoPathChanged);
    videoPathTrigger.addListener(this, &InputManager::onVideoPathTriggered);
}

void InputManager::update() {
    if (camToggle) {
        vidGrabber.update();
    }
    
    if (syphonToggle) {
        auto& servers = syphonDir.getServerList();
        bool hasServer = !servers.empty();
        if (hasServer) {
            int idx = ofClamp(syphonServerIndex, 0, servers.size() - 1);
            std::string serverID = servers[idx].appName + ":" + servers[idx].serverName;
            
            if (serverID != lastSyphonServerName) {
                syphonClient.set(servers[idx]);
                lastSyphonServerName = serverID;
                ofLogNotice("InputManager") << "Connected to Syphon Server: " << serverID;
            }
        }

        // Drawing an ofxSyphonClient that was never set() logs a "not setup"
        // error every frame and never produces a frame anyway - skip it
        // until an actual server is available.
        if (hasServer) {
            syphonFbo.begin();
            ofClear(0, 0, 0, 255);
            syphonClient.draw(0, 0, syphonFbo.getWidth(), syphonFbo.getHeight());
            syphonFbo.end();
        }
    }

    if (videoToggle && videoPlayer.isLoaded()) {
        if (!videoPlayer.isPlaying()) {
            videoPlayer.play();
            videoPlayer.setLoopState(OF_LOOP_NORMAL);
        }
        videoPlayer.update();
    }
}

void InputManager::drawGui() {
    if (active) {
        gui.draw();
    }
}

ofTexture& InputManager::getCameraTexture() {
    return overrideTex ? *overrideTex : vidGrabber.getTexture();
}

ofTexture& InputManager::getSyphonTexture() {
    return overrideTex ? *overrideTex : syphonFbo.getTexture();
}

ofTexture& InputManager::getVideoTexture() {
    return overrideTex ? *overrideTex : videoPlayer.getTexture();
}

void InputManager::loadVideo(string path) {
    videoPlayer.loadAsync(path);
    videoPlayer.setVolume(0);
    currentVideoPath = path;
    videoToggle = true;
}

ofParameterGroup& InputManager::getParameters() {
    return params;
}

void InputManager::onCamDeviceChanged(int& index) {
    vidGrabber.close();
    vidGrabber.setDeviceID(index);
    vidGrabber.setDesiredFrameRate(30);
    vidGrabber.setup(640, 480);
}

void InputManager::onVideoPathChanged(string& path) {
    if (path != "" && path != videoPlayer.getMoviePath()) {
        loadVideo(path);
    }
}

void InputManager::onVideoPathTriggered() {
    string path = MacHelper::openFileDialog("Select Video File", {"mov", "mp4", "m4v", "avi"});
    if (path != "") {
        currentVideoPath = path;
    }
}
