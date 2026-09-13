#pragma once

#include "ofMain.h"
#include "ofxPostGlitch.h"

class SafePostGlitch : public ofxPostGlitch {
public:
    SafePostGlitch() : ofxPostGlitch() {
        reloadShaders();
    }

    static const std::vector<std::string>& getShaderNames() {
        static const std::vector<std::string> names = {
            "Shaders/convergence",
            "Shaders/glow",
            "Shaders/shaker",
            "Shaders/cut_slider",
            "Shaders/twist",
            "Shaders/outline",
            "Shaders/noise",
            "Shaders/slitscan",
            "Shaders/swell",
            "Shaders/invert",
            "Shaders/crHighContrast",
            "Shaders/crBlueraise",
            "Shaders/crRedraise",
            "Shaders/crGreenraise",
            "Shaders/crRedinvert",
            "Shaders/crBlueinvert",
            "Shaders/crGreeninvert"
        };
        return names;
    }

    void reloadShaders() {
        const auto& names = getShaderNames();
        for (int i = 0; i < GLITCH_NUM && i < (int)names.size(); i++) {
            if (!shader[i].isLoaded()) {
                shader[i].load(names[i]);
            }
        }
    }

    void setup(ofFbo* buffer_) {
        targetBuffer = buffer_;
        if (targetBuffer) {
            buffer_size.set(targetBuffer->getWidth(), targetBuffer->getHeight());
            if (!ShadingBuffer.isAllocated() || 
                ShadingBuffer.getWidth() != buffer_size.x || 
                ShadingBuffer.getHeight() != buffer_size.y) {
                ShadingBuffer.allocate(buffer_size.x, buffer_size.y, GL_RGBA);
            }
        }
        reloadShaders();
    }

    void generateFx() {
        if (targetBuffer == nullptr || !targetBuffer->isAllocated()) {
            return;
        }

        // Check if any shader is active before doing any work
        bool anyActive = false;
        for (int i = 0; i < GLITCH_NUM; i++) {
            if (bShading[i]) {
                anyActive = true;
                break;
            }
        }
        if (!anyActive) {
            return;
        }

        // Ensure ShadingBuffer matches targetBuffer size
        if (!ShadingBuffer.isAllocated() ||
            ShadingBuffer.getWidth() != targetBuffer->getWidth() ||
            ShadingBuffer.getHeight() != targetBuffer->getHeight()) {
            buffer_size.set(targetBuffer->getWidth(), targetBuffer->getHeight());
            ShadingBuffer.allocate(buffer_size.x, buffer_size.y, GL_RGBA);
        }

        static int step = ofRandom(4, 15);
        float v[2];
        v[0] = ofRandom(3);
        v[1] = ofRandom(3);
        if (ofGetFrameNum() % step == 0) {
            step = ofRandom(10, 30);
            ShadeVal[2] = ofRandom(100);
            ShadeVal[3] = ofRandom(100);
        }

        const auto& names = getShaderNames();

        ofEnableBlendMode(OF_BLENDMODE_ALPHA);
        ofSetColor(255);

        for (int i = 0; i < GLITCH_NUM; i++) {
            if (bShading[i]) {
                // If shader isn't loaded yet, try loading it now
                if (!shader[i].isLoaded() && i < (int)names.size()) {
                    shader[i].load(names[i]);
                }

                // If shader is STILL not loaded, NEVER execute ofRect without shader! Skip this effect!
                if (!shader[i].isLoaded()) {
                    ofLogWarning("SafePostGlitch") 
                        << "Glitch shader [" << (i < (int)names.size() ? names[i] : ofToString(i)) 
                        << "] is not loaded. Skipping to prevent solid white output.";
                    continue;
                }

                shader[i].begin();
                shader[i].setUniformTexture("image", *targetBuffer, 0);
                shader[i].setUniform1i("trueWidth", buffer_size.x);
                shader[i].setUniform1i("trueHeight", buffer_size.y);
                shader[i].setUniform1f("rand", ofRandom(1));
                shader[i].setUniform1f("mouseX", ofGetMouseX());
                shader[i].setUniform1f("mouseY", ofGetMouseY());
                shader[i].setUniform1f("val1", ShadeVal[0]);
                shader[i].setUniform1f("val2", ShadeVal[1]);
                shader[i].setUniform1f("val3", ShadeVal[2]);
                shader[i].setUniform1f("val4", ShadeVal[3]);
                shader[i].setUniform1f("timer", ofGetElapsedTimef());
                shader[i].setUniform2fv("blur_vec", v);

                ShadingBuffer.begin();
                glClearColor(0, 0, 0, 0.0);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                ofSetColor(255);
                ofRect(0, 0, buffer_size.x, buffer_size.y);
                ShadingBuffer.end();
                shader[i].end();

                targetBuffer->begin();
                glClearColor(0, 0, 0, 0.0);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                ofSetColor(255);
                ShadingBuffer.draw(0, 0, buffer_size.x, buffer_size.y);
                targetBuffer->end();
            }
        }
    }
};
