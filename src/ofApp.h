#pragma once

#include "ofMain.h"
#include "ofxGui.h"
#include "ofxSyphon.h"

#include "InputManager.h"
#include "SystemManager.h"
#include "NodeGraph.h"
#include "LiveConsole.h"
#include "NodeGui.h"
#include "HelpOverlay.h"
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
    void mouseScrolled(int x, int y, float scrollX, float scrollY);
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
    ofxSyphonServer masterServer;
    
    // Core Managers
    InputManager inputManager;
    SystemManager systemManager;
    
    // VjLoop v2 Node Engine
    NodeGraph nodeGraph;
    LiveConsole liveConsole;
    NodeGui nodeGui;
    HelpOverlay helpOverlay;
    
    // Master Preview Window
    ofRectangle previewRect{1080.0f, 590.0f, 500.0f, 281.0f};
    ofRectangle previousPreviewRect;
    bool previewFullscreen = false;
    uint64_t lastPreviewClickTime = 0;
    bool draggingPreview = false;
    bool resizingPreview = false;
    ofVec2f dragOffset;
    
    bool showProfiler = false;
    uint64_t lastProfilerReportTime = 0;

    void setupNodeGraph();
    void onGlobalClear();
    
    bool bInitialized = false;
};
