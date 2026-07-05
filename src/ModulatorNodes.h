#pragma once
#include "Node.h"
#include "DataPool.h"
#include <cmath>

class OscillatorNode : public Node {
public:
    OscillatorNode() {
        id = "oscillator";
        typeName = "OscillatorNode";
        
        inputs.push_back({"speed", PinType::FLOAT, true});
        setFloatValue("speed", 1.0f);
        
        inputs.push_back({"amplitude", PinType::FLOAT, true});
        setFloatValue("amplitude", 1.0f);
        
        inputs.push_back({"offset", PinType::FLOAT, true});
        setFloatValue("offset", 0.0f);
        
        outputs.push_back({"out", PinType::FLOAT, false});
    }
    
    void setup(int w, int h) override {}
    
    void update() override {
        float speed = getFloatValue("speed");
        float amp = getFloatValue("amplitude");
        float offset = getFloatValue("offset");
        
        // Generate sine wave
        float val = sin(ofGetElapsedTimef() * speed) * amp + offset;
        
        // Output physically (optional)
        Pin* outPin = getOutputPin("out");
        if (outPin) outPin->floatVal = val;
        
        // Publish to global Data Pool
        DataPool::getInstance().publishFloat(id, val);
    }
    
    void draw() override {}
};
