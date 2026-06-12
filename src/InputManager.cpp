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
    syphonFbo.allocate(1280, 720, GL_RGB);
    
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
        if (!servers.empty()) {
            int idx = ofClamp(syphonServerIndex, 0, servers.size() - 1);
            syphonClient.set(servers[idx]);
        }
        
        syphonFbo.begin();
        ofClear(0, 0, 0, 255);
        syphonClient.draw(0, 0, syphonFbo.getWidth(), syphonFbo.getHeight());
        syphonFbo.end();
    }

    if (videoToggle && videoPlayer.isLoaded()) {
        videoPlayer.update();
    }
}

void InputManager::drawGui() {
    gui.draw();
}

ofTexture& InputManager::getCameraTexture() {
    return vidGrabber.getTexture();
}

ofTexture& InputManager::getSyphonTexture() {
    return syphonFbo.getTexture();
}

ofTexture& InputManager::getVideoTexture() {
    return videoPlayer.getTexture();
}

void InputManager::loadVideo(string path) {
    videoPlayer.setVolume(0);
    videoPlayer.load(path);
    if (videoPlayer.isLoaded()) {
        videoPlayer.play();
        videoPlayer.setLoopState(OF_LOOP_NORMAL);
        currentVideoPath = path;
        videoToggle = true;
    }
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
