#pragma once

#include "Node.h"
#include "AiManager.h"

class AiGlslNode : public Node {
public:
    ofFbo internalFbo;
    ofMesh quadMesh;
    ofShader shader;
    bool bShaderLoaded = false;
    bool bWaiting = false;
    std::string currentPrompt = "A rotating neon magenta cube with grid lines";
    int currentReqId = -1;
    
    std::string pendingShaderString = "";
    bool bHasPendingShader = false;

    AiGlslNode() {
        id = "ai_glsl";
        typeName = "AiGlslNode";
        inputs.push_back({"in", PinType::TEXTURE, true});
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        // Add listener for AiManager
        ofAddListener(AiManager::getInstance().onShaderGenerated, this, &AiGlslNode::onShaderGenerated);
    }
    
    ~AiGlslNode() {
        ofRemoveListener(AiManager::getInstance().onShaderGenerated, this, &AiGlslNode::onShaderGenerated);
    }
    
    void setup(int w, int h) override {
        internalFbo.allocate(w, h, GL_RGBA);
        internalFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);

        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        internalFbo.end();

        // Full-frame quad carrying explicit texture coordinates. ofDrawRectangle
        // emits none, which left gl_TexCoord[0] at (0,0) for every fragment, so
        // any generated shader sampling tex0 by texcoord read a single texel.
        // sampler2DRect coords are in pixels, so span 0..w / 0..h.
        quadMesh.clear();
        quadMesh.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);
        quadMesh.addVertex(glm::vec3(0, 0, 0));  quadMesh.addTexCoord(glm::vec2(0, 0));
        quadMesh.addVertex(glm::vec3(w, 0, 0));  quadMesh.addTexCoord(glm::vec2(w, 0));
        quadMesh.addVertex(glm::vec3(0, h, 0));  quadMesh.addTexCoord(glm::vec2(0, h));
        quadMesh.addVertex(glm::vec3(w, h, 0));  quadMesh.addTexCoord(glm::vec2(w, h));
    }
    
    // Call this from GUI or console to trigger generation
    void generateShader(const std::string& prompt) {
        currentPrompt = prompt;
        currentReqId = AiManager::getInstance().requestGlslShader(prompt);
        if (currentReqId != -1) {
            bWaiting = true;
            ofLogNotice("AiGlslNode") << "Generating shader for prompt: " << prompt;
        }
    }
    
    void onShaderGenerated(std::pair<int, std::string>& data) {
        if (data.first == currentReqId) {
            bWaiting = false;
            std::string glsl = data.second;
            
            if (glsl.empty()) {
                ofLogError("AiGlslNode") << "Received empty shader.";
                return;
            }
            
            // Queue the string to be compiled safely on the main OpenGL thread in update()
            pendingShaderString = glsl;
            bHasPendingShader = true;
        }
    }

    void update() override {
        // Compile pending shaders safely on main thread
        if (bHasPendingShader) {
            bHasPendingShader = false;
            ofShader tempShader;
            bool success = tempShader.setupShaderFromSource(GL_FRAGMENT_SHADER, pendingShaderString);
            if (success && tempShader.linkProgram()) {
                shader = tempShader;
                bShaderLoaded = true;
                ofLogNotice("AiGlslNode") << "Shader compiled and linked successfully!";
            } else {
                ofLogError("AiGlslNode") << "Failed to compile generated shader:\n" << pendingShaderString;
            }
        }
        
        ofTexture* inTex = getConnectedTexture("in");
        
        internalFbo.begin();
        ofClear(0, 0, 0, 255);
        
        if (bShaderLoaded) {
            shader.begin();
            shader.setUniform1f("time", ofGetElapsedTimef());
            shader.setUniform2f("resolution", internalFbo.getWidth(), internalFbo.getHeight());
            
            bool hasInput = (inTex && inTex->isAllocated());
            if (hasInput) {
                shader.setUniformTexture("tex0", *inTex, 1);
            }
            shader.setUniform1i("hasInput", hasInput ? 1 : 0);

            ofSetColor(255);
            quadMesh.draw();

            shader.end();
        } else if (inTex) {
            // Passthrough if no shader is generated yet
            ofSetColor(255);
            inTex->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
        } else if (bWaiting) {
            // Draw simple waiting indicator
            ofSetColor(255, 0, 0);
            ofDrawBitmapString("WAITING FOR AI GENERATION...", 50, 50);
        }
        
        internalFbo.end();
        
        Pin* outPin = getOutputPin("out");
        if (outPin) {
            outPin->textureVal = &internalFbo.getTexture();
        }
    }

    void draw() override {}
};
