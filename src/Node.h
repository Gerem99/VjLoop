#pragma once
#include "ofMain.h"
#include <string>
#include <vector>

enum class PinType {
    TEXTURE,
    FLOAT,
    INT,
    VEC2,
    VEC3,
    COLOR
};

struct Pin {
    std::string name;
    PinType type;
    bool isInput;

    // Backed by a bool parameter - drawn as a compact toggle rather than a
    // slider, which saves a lot of room on plugin nodes.
    bool isToggle = false;
    
    // Connection info
    std::string connectedNodeId = "";
    std::string connectedPinName = "";
    std::string dataSourceName = ""; // For VDMX-style global data pool routing
    
    // Values
    float floatVal = 0.0f;
    int intVal = 0;
    float minVal = 0.0f;
    float maxVal = 1.0f;
    ofVec2f vec2Val;
    ofVec3f vec3Val;
    ofColor colorVal;
    ofTexture* textureVal = nullptr; // Output textures are assigned here
};

class Node {
public:
    virtual ~Node() {}
    
    std::string id;
    std::string typeName;
    bool active = true;
    float lastExecutionTimeMs = 0.0f;
    
    // GUI position for the node visual representation
    ofVec2f pos{100, 100};
    ofVec2f size{180, 140};
    // Collapsed nodes draw as just their header bar (double-click the header)
    bool collapsed = true;
    
    std::vector<Pin> inputs;
    std::vector<Pin> outputs;
    
    virtual void setup(int width, int height) = 0;
    virtual void update() = 0;
    virtual void draw() {}
    
    // Optional rendering over the node UI (like error texts or custom visualizations)
    virtual void drawNodeOverlay(float x, float y, float w, float h) {}
    
    // Optional parameter drawing callback
    virtual void keyPressed(int key) {}
    virtual void keyReleased(int key) {}
    
    Pin* getInputPin(const std::string& name) {
        for (auto& p : inputs) {
            if (p.name == name) return &p;
        }
        return nullptr;
    }
    
    Pin* getOutputPin(const std::string& name) {
        for (auto& p : outputs) {
            if (p.name == name) return &p;
        }
        return nullptr;
    }
    
    // Helper to get connected texture
    ofTexture* getConnectedTexture(const std::string& inputPinName, ofTexture* defaultTexture = nullptr) {
        Pin* pin = getInputPin(inputPinName);
        if (pin && !pin->connectedNodeId.empty() && pin->textureVal) {
            return pin->textureVal;
        }
        return defaultTexture;
    }
    
    // Helper to get values
    float getFloatValue(const std::string& inputPinName) {
        Pin* pin = getInputPin(inputPinName);
        if (pin) return pin->floatVal;
        return 0.0f;
    }
    
    int getIntValue(const std::string& inputPinName) {
        Pin* pin = getInputPin(inputPinName);
        if (pin) return pin->intVal;
        return 0;
    }
    
    ofVec2f getVec2Value(const std::string& inputPinName) {
        Pin* pin = getInputPin(inputPinName);
        if (pin) return pin->vec2Val;
        return ofVec2f(0, 0);
    }
    
    ofVec3f getVec3Value(const std::string& inputPinName) {
        Pin* pin = getInputPin(inputPinName);
        if (pin) return pin->vec3Val;
        return ofVec3f(0, 0, 0);
    }
    
    ofColor getColorValue(const std::string& inputPinName) {
        Pin* pin = getInputPin(inputPinName);
        if (pin) return pin->colorVal;
        return ofColor(255);
    }
    
    void setFloatValue(const std::string& pinName, float val) {
        Pin* pin = getInputPin(pinName);
        if (!pin) pin = getOutputPin(pinName);
        if (pin) pin->floatVal = val;
    }
    
    void setIntValue(const std::string& pinName, int val) {
        Pin* pin = getInputPin(pinName);
        if (!pin) pin = getOutputPin(pinName);
        if (pin) pin->intVal = val;
    }
};
