#pragma once

#include "Node.h"
#include "InputManager.h"
#include "AlchemyPlugin.h"
#include "TextGeneratorPlugin.h"
#include "GlitchLibraryPlugin.h"
#include "LiveDatamoshPlugin.h"
#include "RuttEtraPlugin.h"

// Base wrapper exposing a plugin as a node. Every parameter the plugin
// publishes through getParameters() becomes an input pin, so wrapped plugins
// are controllable from the Live Console ("datamosh.Blend Amount = 0.4") and
// can be driven by modulator nodes - without this they had only a texture pin
// and were unreachable in node mode.
template<typename T>
class PluginNodeWrapper : public Node {
public:
    std::shared_ptr<T> plugin;
    ofFbo internalFbo;
    InputManager* inputManager = nullptr;

    // Pin name -> the plugin parameter it drives
    struct ParamBinding {
        std::string pinName;
        ofAbstractParameter* param = nullptr;
        PinType type = PinType::FLOAT;
    };
    std::vector<ParamBinding> paramBindings;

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

        // Parameters only exist once the plugin has run its own setup()
        bindParameters(plugin->getParameters());
    }

    // Walk the plugin's parameter tree and mirror each scalar parameter as a
    // pin seeded with the parameter's current value.
    void bindParameters(ofParameterGroup& group) {
        for (std::size_t i = 0; i < group.size(); i++) {
            ofAbstractParameter& p = group.get(i);

            if (dynamic_cast<ofParameterGroup*>(&p)) {
                bindParameters(group.getGroup(i));
                continue;
            }

            if (p.isOfType<float>()) {
                if (Pin* pin = addParamPin(p, PinType::FLOAT)) {
                    pin->floatVal = p.cast<float>().get();
                }
            } else if (p.isOfType<int>()) {
                if (Pin* pin = addParamPin(p, PinType::INT)) {
                    pin->intVal = p.cast<int>().get();
                    pin->floatVal = (float)pin->intVal;
                }
            } else if (p.isOfType<bool>()) {
                // Exposed as an int pin: 0 = off, anything else = on
                if (Pin* pin = addParamPin(p, PinType::INT)) {
                    pin->isToggle = true;
                    pin->intVal = p.cast<bool>().get() ? 1 : 0;
                    pin->floatVal = (float)pin->intVal;
                }
            }
            // Other types (colors, strings) stay GUI-only for now.
        }
    }

    // Returns the new pin, or nullptr if it was skipped (unnamed or duplicate).
    Pin* addParamPin(ofAbstractParameter& p, PinType type) {
        std::string name = p.getName();
        if (name.empty() || getInputPin(name)) return nullptr;
        inputs.push_back({name, type, true});
        paramBindings.push_back({name, &p, type});
        return getInputPin(name);
    }

    // Push pin values into the plugin's parameters. Only writes on change so
    // the GUI stays usable - otherwise a stale pin would fight every slider.
    void applyParameterPins() {
        for (auto& b : paramBindings) {
            Pin* pin = getInputPin(b.pinName);
            if (!pin || !b.param) continue;

            if (b.type == PinType::FLOAT && b.param->template isOfType<float>()) {
                auto& param = b.param->template cast<float>();
                if (param.get() != pin->floatVal) param.set(pin->floatVal);
            } else if (b.type == PinType::INT) {
                if (b.param->template isOfType<int>()) {
                    auto& param = b.param->template cast<int>();
                    if (param.get() != pin->intVal) param.set(pin->intVal);
                } else if (b.param->template isOfType<bool>()) {
                    auto& param = b.param->template cast<bool>();
                    bool wanted = (pin->intVal != 0);
                    if (param.get() != wanted) param.set(wanted);
                }
            }
        }
    }

    void update() override {
        applyParameterPins();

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
