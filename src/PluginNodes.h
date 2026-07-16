#pragma once

#include "Node.h"
#include "InputManager.h"
#include "AlchemyPlugin.h"
#include "TextGeneratorPlugin.h"
#include "GlitchLibraryPlugin.h"
#include "LiveDatamoshPlugin.h"
#include "RuttEtraPlugin.h"

// Base wrapper for plugins that don't need complex parameter setups yet
template<typename T>
class PluginNodeWrapper : public Node {
public:
    std::shared_ptr<T> plugin;
    ofFbo internalFbo;
    InputManager* inputManager = nullptr;
    
    PluginNodeWrapper(InputManager* im, const std::string& nodeId, const std::string& type) 
        : inputManager(im) {
        id = nodeId;
        typeName = type;
        inputs.push_back({"in", PinType::TEXTURE, true});
        outputs.push_back({"out", PinType::TEXTURE, false});
        plugin = std::make_shared<T>();
    }
    
    void setup(int w, int h) override {
        plugin->setup(w, h);
        internalFbo.allocate(w, h, GL_RGBA);
        internalFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        
        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        internalFbo.end();
    }
    
    void update() override {
        ofTexture* inTex = getConnectedTexture("in");
        
        if (!active) {
            // Bypass mode: Draw input directly if available
            internalFbo.begin();
            ofClear(0, 0, 0, 0);
            if (inTex) {
                ofSetColor(255);
                inTex->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
            }
            internalFbo.end();
        } else {
            if (inTex && inputManager) {
                // Override the input manager to feed our node graph texture to the plugin
                inputManager->setOverrideTexture(inTex);
                plugin->update(*inputManager);
                
                internalFbo.begin();
                ofClear(0, 0, 0, 0);
                internalFbo.end();
                
                plugin->draw(internalFbo, *inputManager);
                inputManager->clearOverrideTexture();
            } else if (inputManager) {
                // If nothing is connected, we still update it but without an override
                plugin->update(*inputManager);
                
                internalFbo.begin();
                ofClear(0, 0, 0, 0);
                internalFbo.end();
                
                plugin->draw(internalFbo, *inputManager);
            }
        }
        
        // Pass result out
        Pin* outPin = getOutputPin("out");
        if (outPin) {
            outPin->textureVal = &internalFbo.getTexture();
        }
    }
    
    void draw() override {}
};

class AlchemyNode : public PluginNodeWrapper<AlchemyPlugin> {
public:
    AlchemyNode(InputManager* im) : PluginNodeWrapper<AlchemyPlugin>(im, "alchemy", "AlchemyNode") {}
};

class TextNode : public PluginNodeWrapper<TextGeneratorPlugin> {
public:
    TextNode(InputManager* im) : PluginNodeWrapper<TextGeneratorPlugin>(im, "text", "TextNode") {}
};

class GlitchNode : public PluginNodeWrapper<GlitchLibraryPlugin> {
public:
    GlitchNode(InputManager* im) : PluginNodeWrapper<GlitchLibraryPlugin>(im, "glitch", "GlitchNode") {}
};

class DatamoshNode : public PluginNodeWrapper<LiveDatamoshPlugin> {
public:
    DatamoshNode(InputManager* im) : PluginNodeWrapper<LiveDatamoshPlugin>(im, "datamosh", "DatamoshNode") {}
};

class RuttEtraNode : public PluginNodeWrapper<RuttEtraPlugin> {
public:
    RuttEtraNode(InputManager* im) : PluginNodeWrapper<RuttEtraPlugin>(im, "rutt_etra", "RuttEtraNode") {}
};

// A node to blend two textures (overlaying text/alchemy on top of glitched backgrounds)
class MixNode : public Node {
public:
    ofFbo internalFbo;

    MixNode() {
        id = "mix";
        typeName = "MixNode";
        inputs.push_back({"bg", PinType::TEXTURE, true});
        inputs.push_back({"fg", PinType::TEXTURE, true});
        inputs.push_back({"opacity", PinType::FLOAT, true});
        inputs.push_back({"blendMode", PinType::INT, true}); // 0: Alpha, 1: Add, 2: Screen, 3: Multiply
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        // Defaults
        setFloatValue("opacity", 1.0f);
        setIntValue("blendMode", 0);
    }
    
    void setup(int w, int h) override {
        internalFbo.allocate(w, h, GL_RGBA);
        internalFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        
        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        internalFbo.end();
    }
    
    void update() override {
        ofTexture* bgTex = getConnectedTexture("bg");
        ofTexture* fgTex = getConnectedTexture("fg");

        if (!active) {
            getOutputPin("out")->textureVal = bgTex;
            return;
        }

        float opacity = getFloatValue("opacity");
        int blendMode = getIntValue("blendMode");

        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        
        // Draw Background
        if (bgTex) {
            ofSetColor(255);
            ofDisableAlphaBlending();
            bgTex->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
        }
        
        // Draw Foreground on top
        if (fgTex) {
            if (blendMode == 1) ofEnableBlendMode(OF_BLENDMODE_ADD);
            else if (blendMode == 2) ofEnableBlendMode(OF_BLENDMODE_SCREEN);
            else if (blendMode == 3) ofEnableBlendMode(OF_BLENDMODE_MULTIPLY);
            else ofEnableAlphaBlending(); // 0 is Alpha
            
            ofSetColor(255, 255, 255, opacity * 255.0f);
            fgTex->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
            ofDisableAlphaBlending();
        }
        
        internalFbo.end();
        
        // Set Output
        Pin* outPin = getOutputPin("out");
        if (outPin) {
            outPin->textureVal = &internalFbo.getTexture();
        }
    }
    
    void draw() override {}
};
