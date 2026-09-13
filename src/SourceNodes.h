#pragma once
#include "Node.h"
#include "InputManager.h"

class CameraNode : public Node {
public:
    InputManager* inputManager = nullptr;
    
    CameraNode(InputManager* im) : inputManager(im) {
        id = "cam";
        typeName = "CameraNode";
        outputs.push_back({"out", PinType::TEXTURE, false});
    }
    
    void setup(int w, int h) override {}
    
    void update() override {
        Pin* outPin = getOutputPin("out");
        if (outPin && inputManager) {
            // Auto-enable the camera if this node exists and is updating
            if (!inputManager->isCameraToggleOn()) {
                inputManager->setCameraActive(true);
                ofLogNotice("CameraNode") << "Auto-enabled master camera feed.";
            }
            
            if (inputManager->isCameraActive()) {
                outPin->textureVal = &inputManager->getCameraTexture();
            } else {
                outPin->textureVal = nullptr;
            }
        }
    }
    
    void draw() override {}
};

class VideoNode : public Node {
public:
    InputManager* inputManager = nullptr;
    
    VideoNode(InputManager* im) : inputManager(im) {
        id = "video";
        typeName = "VideoNode";
        outputs.push_back({"out", PinType::TEXTURE, false});
    }
    
    void setup(int w, int h) override {}
    
    void update() override {
        Pin* outPin = getOutputPin("out");
        if (outPin && inputManager) {
            if (!inputManager->isVideoToggleOn()) {
                inputManager->setVideoActive(true);
            }
            
            if (inputManager->isVideoActive()) {
                outPin->textureVal = &inputManager->getVideoTexture();
            } else {
                outPin->textureVal = nullptr;
            }
        }
    }
    
    void draw() override {}
};

class SyphonNode : public Node {
public:
    InputManager* inputManager = nullptr;
    
    SyphonNode(InputManager* im) : inputManager(im) {
        id = "syphon";
        typeName = "SyphonNode";
        outputs.push_back({"out", PinType::TEXTURE, false});
        inputs.push_back({"stream_index", PinType::INT, true});
        inputs.back().minVal = 0.0f;
        inputs.back().maxVal = 10.0f;
        setIntValue("stream_index", 0);
    }
    
    void setup(int w, int h) override {}
    
    void update() override {
        Pin* outPin = getOutputPin("out");
        if (outPin && inputManager) {
            if (!inputManager->isSyphonToggleOn()) {
                inputManager->setSyphonActive(true);
            }
            
            // Forward the node's selected stream index to the input manager
            int selectedIndex = getIntValue("stream_index");
            if (inputManager->getParameters().contains("Syphon Server")) {
                inputManager->getParameters().getInt("Syphon Server") = selectedIndex;
            }
            
            if (inputManager->isSyphonActive()) {
                outPin->textureVal = &inputManager->getSyphonTexture();
            } else {
                outPin->textureVal = nullptr;
            }
        }
    }
    
    void draw() override {}
};

class OutputNode : public Node {
public:
    ofFbo internalFbo;
    
    OutputNode() {
        id = "output";
        typeName = "OutputNode";
        inputs.push_back({"in", PinType::TEXTURE, true});
    }
    
    void setup(int w, int h) override {
        internalFbo.allocate(w, h, GL_RGBA);
        internalFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        
        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        internalFbo.end();
    }

    void update() override {
        Pin* inPin = getInputPin("in");
        internalFbo.begin();
        ofClear(0, 0, 0, 255);
        if (active && inPin && inPin->textureVal && inPin->textureVal->isAllocated()) {
            ofSetColor(255);
            inPin->textureVal->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
        }
        internalFbo.end();
    }

    void draw() override {}
};

class SyphonOutNode : public Node {
public:
    ofFbo internalFbo;
    ofxSyphonServer syphonServer;
    
    SyphonOutNode() {
        id = "syphon_out";
        typeName = "SyphonOutNode";
        inputs.push_back({"in", PinType::TEXTURE, true});
    }
    
    void setup(int w, int h) override {
        syphonServer.setName("LOOP Node Output");
        internalFbo.allocate(w, h, GL_RGBA);
        internalFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        
        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        internalFbo.end();
    }
    
    void update() override {
        ofTexture* inTex = getConnectedTexture("in");

        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        if (active && inTex && inTex->isAllocated()) {
            ofSetColor(255);
            inTex->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
        }
        internalFbo.end();

        syphonServer.publishTexture(&internalFbo.getTexture());
    }
    
    void draw() override {}
};
