#pragma once

#include "ofMain.h"
#include "ofxGui.h"
#include "ofxSyphon.h"
#include "LoopPlugin.h"
#include "GlitchLibraryPlugin.h"
#include "LiveDatamoshPlugin.h"
#include "AlchemyPlugin.h"
#include "AlchemyV2Plugin.h"
#include "RuttEtraPlugin.h"
#include "TextGeneratorPlugin.h"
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
    ofFbo pluginIntermediateFbo;
    ofFbo chainFbo; // Snapshot of masterFbo per-plugin, feeds "Chain" input source
    ofxSyphonServer masterServer;
    
    // Core Managers
    InputManager inputManager;
    SystemManager systemManager;
    
    // Plugins
    std::vector<std::shared_ptr<LoopPlugin>> plugins;
    int selectedPluginIndex = -1;
    
    // Main UI
    ofxPanel pluginGui; // Dynamic panel for selected plugin
    static constexpr float kPluginGuiViewportHeight = 480.0f; // clip long panels instead of letting them spill off-screen
    static constexpr float kPluginGuiScrollbarWidth = 6.0f;
    float pluginGuiScroll = 0.0f;
    bool draggingPluginGuiScrollbar = false;
    float pluginGuiScrollbarGrabDy = 0.0f;
    void drawPluginGui();
    ofRectangle getPluginGuiScrollbarTrack() const;
    ofRectangle getPluginGuiScrollbarThumb(const ofRectangle& track, float contentHeight) const;
    ofRectangle previewRect{1080.0f, 590.0f, 500.0f, 281.0f};
    ofRectangle previousPreviewRect;
    bool previewFullscreen = false;
    uint64_t lastPreviewClickTime = 0;
    bool draggingPreview = false;
    bool resizingPreview = false;
    ofVec2f dragOffset;
    
    // VjLoop v2 Node Engine
    NodeGraph nodeGraph;
    LiveConsole liveConsole;
    NodeGui nodeGui;
    HelpOverlay helpOverlay;
    int engineMode = 0; // 0: Plugins, 1: Node Graph
    
    void setupNodeGraph();
    void updatePluginGui();
    void onGlobalClear();
    
    bool bInitialized = false;
};
