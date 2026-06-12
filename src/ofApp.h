#pragma once

#include "ofMain.h"
#include "ofxGui.h"
#include "ofxSyphon.h"
#include "LoopPlugin.h"
#include "GlitchLibraryPlugin.h"
#include "LiveDatamoshPlugin.h"
#include "AlchemyPlugin.h"
#include "RuttEtraPlugin.h"
#include "TextGeneratorPlugin.h"
#include "InputManager.h"
#include "SystemManager.h"
#include <vector>
#include <memory>

class ofApp : public ofBaseApp {
public:
    void setup();
    void update();
    void draw();
    void keyPressed(int key);
    void keyReleased(int key);
    void mouseMoved(int x, int y);
    void mouseDragged(int x, int y, int button);
    void mousePressed(int x, int y, int button);
    void mouseReleased(int x, int y, int button);
    void mouseEntered(int x, int y);
    void mouseExited(int x, int y);
    void windowResized(int w, int h);
    void dragEvent(ofDragInfo dragInfo);
    void gotMessage(ofMessage msg);
    
    void setWindows(shared_ptr<ofAppBaseWindow> main, shared_ptr<ofAppBaseWindow> drawing) {
        mainWindow = main;
        drawingWindow = drawing;
    }

private:
    shared_ptr<ofAppBaseWindow> mainWindow;
    shared_ptr<ofAppBaseWindow> drawingWindow;
    
    // Master Composition
    ofFbo masterFbo;
    ofFbo pluginIntermediateFbo;
    ofxSyphonServer masterServer;
    
    // Core Managers
    InputManager inputManager;
    SystemManager systemManager;
    
    // Plugins
    std::vector<std::shared_ptr<LoopPlugin>> plugins;
    int selectedPluginIndex = -1;
    
    // Main UI
    ofxPanel pluginGui; // Dynamic panel for selected plugin
    
    void updatePluginGui();
    void onGlobalClear();
    
    bool bInitialized = false;
};
