#pragma once
#include "ofMain.h"

class InputManager; // Forward declaration

class LoopPlugin {
public:
    virtual ~LoopPlugin() {}
    
    // Core lifecycle
    virtual void setup(int width, int height) = 0;
    virtual void update(InputManager& inputManager) = 0;
    
    // Draw directly into the provided FBO
    virtual void draw(ofFbo& renderTarget, InputManager& inputManager) = 0;
    
    // Return the parameter group to be added to the master GUI
    virtual ofParameterGroup& getParameters() = 0;
    
    // UI Preview helper
    virtual void drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
        // Default implementation draws a simple label if not overridden
        ofPushStyle();
        ofFill();
        ofSetColor(0);
        ofDrawRectangle(x, y, w, h);
        ofSetColor(255);
        ofDrawBitmapString(name + " Preview", x + 10, y + h/2);
        ofPopStyle();
    }

    // Input events
    virtual void keyPressed(int key) {}
    virtual void keyReleased(int key) {}
    virtual void mousePressed(int x, int y, int button) {}
    virtual void mouseDragged(int x, int y, int button) {}
    virtual void mouseMoved(int x, int y) {}
    virtual void mouseReleased(int x, int y, int button) {}
    virtual void mouseEntered(int x, int y) {}
    virtual void mouseExited(int x, int y) {}

    virtual bool loadVideo(string path) {
        filePath = path;
        return true;
    }

    // Whether this plugin currently wants to be fed the running master
    // composite ("Chain" input source) instead of a raw Cam/File/Syphon
    // feed. Overridden by plugins with more than one selectable source
    // (e.g. LiveDatamoshPlugin's independent Source A/B).
    virtual bool needsChainInput() const {
        return inputSource == 3;
    }

    // Core properties
    ofParameter<bool> active{"Active", false};
    ofParameter<float> opacity{"Opacity", 1.0f, 0.0f, 1.0f};
    ofParameter<int> inputSource{"Input Source", 0, 0, 3}; // 0: Cam, 1: File, 2: Syphon, 3: Chain
    ofParameter<int> blendMode{"Blend Mode", 0, 0, 3}; // 0: Alpha, 1: Add, 2: Screen, 3: Multiply
    ofParameter<string> filePath{"File Path", ""};
    ofParameter<void> filePathTrigger{"Select File"};
    
    std::string name = "Unnamed Plugin";
};
