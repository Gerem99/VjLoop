#pragma once
#include "Node.h"

class FeedbackNode : public Node {
public:
    ofFbo fbos[2];
    int currentFboIndex = 0;
    
    FeedbackNode() {
        id = "feedback";
        typeName = "FeedbackNode";
        
        inputs.push_back({"in", PinType::TEXTURE, true});
        inputs.push_back({"scale", PinType::FLOAT, true});
        inputs.push_back({"rotate", PinType::FLOAT, true});
        inputs.push_back({"offsetX", PinType::FLOAT, true});
        inputs.push_back({"offsetY", PinType::FLOAT, true});
        inputs.push_back({"decay", PinType::FLOAT, true});
        
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        setFloatValue("scale", 1.01f);
        setFloatValue("rotate", 0.0f);
        setFloatValue("offsetX", 0.0f);
        setFloatValue("offsetY", 0.0f);
        setFloatValue("decay", 0.92f);
    }
    
    void setup(int w, int h) override {
        for (int i = 0; i < 2; i++) {
            fbos[i].allocate(w, h, GL_RGBA);
            fbos[i].getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
            fbos[i].begin();
            ofClear(0, 0, 0, 0);
            fbos[i].end();
        }
    }
    
    void update() override {}
    
    void draw() override {
        ofTexture* inputTex = getConnectedTexture("in");
        
        if (!active) {
            getOutputPin("out")->textureVal = inputTex;
            return;
        }
        
        int nextFboIndex = 1 - currentFboIndex;
        ofFbo& prevFbo = fbos[currentFboIndex];
        ofFbo& nextFbo = fbos[nextFboIndex];
        
        float scale = getFloatValue("scale");
        float rotate = getFloatValue("rotate");
        float offsetX = getFloatValue("offsetX");
        float offsetY = getFloatValue("offsetY");
        float decay = getFloatValue("decay");
        
        nextFbo.begin();
        ofClear(0, 0, 0, 0);

        ofEnableAlphaBlending();

        // 1. Fresh input at the bottom - an opaque source (camera) drawn on
        //    top would completely cover the accumulated trails.
        if (inputTex && inputTex->isAllocated()) {
            ofSetColor(255, 255, 255, 255);
            inputTex->draw(0, 0, nextFbo.getWidth(), nextFbo.getHeight());
        }

        // 2. Decayed, transformed history over it (feedback accumulation)
        ofPushMatrix();
        ofTranslate(nextFbo.getWidth() / 2.0f + offsetX, nextFbo.getHeight() / 2.0f + offsetY);
        ofRotateDeg(rotate);
        ofScale(scale, scale);

        ofSetColor(255, 255, 255, decay * 255.0f);
        prevFbo.draw(-prevFbo.getWidth() / 2.0f, -prevFbo.getHeight() / 2.0f);
        ofPopMatrix();

        ofDisableAlphaBlending();
        nextFbo.end();
        
        currentFboIndex = nextFboIndex;
        getOutputPin("out")->textureVal = &fbos[currentFboIndex].getTexture();
    }
};
