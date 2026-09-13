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
        float lastPinVal = 0.0f;
        float lastParamVal = 0.0f;
        bool initialized = false;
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
                addParamPin(p, PinType::FLOAT);
            } else if (p.isOfType<int>()) {
                addParamPin(p, PinType::INT);
            } else if (p.isOfType<bool>()) {
                addParamPin(p, PinType::INT);
            }
            // Other types (colors, strings) stay GUI-only for now.
        }
    }

    // Returns the new pin, or nullptr if it was skipped (unnamed or duplicate).
    Pin* addParamPin(ofAbstractParameter& p, PinType type) {
        std::string name = p.getName();
        if (name.empty() || getInputPin(name)) return nullptr;
        
        Pin pin;
        pin.name = name;
        pin.type = type;
        pin.isInput = true;
        
        float initialVal = 0.0f;
        if (p.isOfType<float>()) {
            pin.minVal = p.cast<float>().getMin();
            pin.maxVal = p.cast<float>().getMax();
            initialVal = p.cast<float>().get();
            pin.floatVal = initialVal;
        } else if (p.isOfType<int>()) {
            pin.minVal = (float)p.cast<int>().getMin();
            pin.maxVal = (float)p.cast<int>().getMax();
            initialVal = (float)p.cast<int>().get();
            pin.intVal = (int)initialVal;
            pin.floatVal = initialVal;
        } else if (p.isOfType<bool>()) {
            pin.minVal = 0.0f;
            pin.maxVal = 1.0f;
            initialVal = p.cast<bool>().get() ? 1.0f : 0.0f;
            pin.intVal = (int)initialVal;
            pin.floatVal = initialVal;
            pin.isToggle = true;
        }
        
        inputs.push_back(pin);
        paramBindings.push_back({name, &p, type, initialVal, initialVal, true});
        return getInputPin(name);
    }

    // Synchronize pin values and plugin parameters bi-directionally without clobbering:
    // 1. If pin is connected to a cable or data pool, pin value drives the parameter.
    // 2. If pin is unconnected:
    //    - If user dragged slider/toggle in NodeGui (pin changed), update parameter.
    //    - If user pressed shortcut or code changed parameter, update pin to match.
    void applyParameterPins() {
        for (auto& b : paramBindings) {
            Pin* pin = getInputPin(b.pinName);
            if (!pin || !b.param) continue;

            bool isConnected = (!pin->connectedNodeId.empty() || !pin->dataSourceName.empty());

            if (b.type == PinType::FLOAT && b.param->template isOfType<float>()) {
                auto& param = b.param->template cast<float>();
                float currentParam = param.get();
                float currentPin = pin->floatVal;

                if (!b.initialized) {
                    b.lastPinVal = currentPin;
                    b.lastParamVal = currentParam;
                    b.initialized = true;
                }

                if (isConnected) {
                    if (currentParam != currentPin) {
                        param.set(currentPin);
                    }
                    b.lastPinVal = currentPin;
                    b.lastParamVal = param.get();
                } else {
                    if (std::abs(currentPin - b.lastPinVal) > 0.0001f) {
                        param.set(currentPin);
                        b.lastParamVal = param.get();
                        b.lastPinVal = currentPin;
                    } else if (std::abs(currentParam - b.lastParamVal) > 0.0001f) {
                        pin->floatVal = currentParam;
                        b.lastPinVal = currentParam;
                        b.lastParamVal = currentParam;
                    }
                }
            } else if (b.type == PinType::INT) {
                if (b.param->template isOfType<int>()) {
                    auto& param = b.param->template cast<int>();
                    int currentParam = param.get();
                    int currentPin = pin->intVal;

                    if (!b.initialized) {
                        b.lastPinVal = (float)currentPin;
                        b.lastParamVal = (float)currentParam;
                        b.initialized = true;
                    }

                    if (isConnected) {
                        if (currentParam != currentPin) {
                            param.set(currentPin);
                        }
                        b.lastPinVal = (float)currentPin;
                        b.lastParamVal = (float)param.get();
                    } else {
                        if (currentPin != (int)b.lastPinVal) {
                            param.set(currentPin);
                            b.lastParamVal = (float)param.get();
                            b.lastPinVal = (float)currentPin;
                        } else if (currentParam != (int)b.lastParamVal) {
                            pin->intVal = currentParam;
                            pin->floatVal = (float)currentParam;
                            b.lastPinVal = (float)currentParam;
                            b.lastParamVal = (float)currentParam;
                        }
                    }
                } else if (b.param->template isOfType<bool>()) {
                    auto& param = b.param->template cast<bool>();
                    bool currentParam = param.get();
                    bool currentPin = (pin->intVal != 0);

                    if (!b.initialized) {
                        b.lastPinVal = currentPin ? 1.0f : 0.0f;
                        b.lastParamVal = currentParam ? 1.0f : 0.0f;
                        b.initialized = true;
                    }

                    if (isConnected) {
                        if (currentParam != currentPin) {
                            param.set(currentPin);
                        }
                        b.lastPinVal = currentPin ? 1.0f : 0.0f;
                        b.lastParamVal = param.get() ? 1.0f : 0.0f;
                    } else {
                        if (currentPin != (b.lastPinVal != 0.0f)) {
                            param.set(currentPin);
                            b.lastParamVal = param.get() ? 1.0f : 0.0f;
                            b.lastPinVal = currentPin ? 1.0f : 0.0f;
                        } else if (currentParam != (b.lastParamVal != 0.0f)) {
                            pin->intVal = currentParam ? 1 : 0;
                            pin->floatVal = currentParam ? 1.0f : 0.0f;
                            b.lastPinVal = currentParam ? 1.0f : 0.0f;
                            b.lastParamVal = currentParam ? 1.0f : 0.0f;
                        }
                    }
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
    
    void keyPressed(int key) override {
        if (plugin) plugin->keyPressed(key);
    }
};

class AlchemyNode : public PluginNodeWrapper<AlchemyPlugin> {
public:
    AlchemyNode(InputManager* im) : PluginNodeWrapper<AlchemyPlugin>(im, "alchemy", "AlchemyNode") {}

    void keyPressed(int key) override {
        if (plugin) plugin->keyPressed(key);
    }
    void keyReleased(int key) override {
        if (plugin) plugin->keyReleased(key);
    }
};

class TextNode : public PluginNodeWrapper<TextGeneratorPlugin> {
public:
    TextNode(InputManager* im) : PluginNodeWrapper<TextGeneratorPlugin>(im, "text", "TextNode") {}

    void keyPressed(int key) override {
        if (active && plugin) plugin->keyPressed(key);
    }
};

class DatamoshNode : public PluginNodeWrapper<LiveDatamoshPlugin> {
public:
    DatamoshNode(InputManager* im) : PluginNodeWrapper<LiveDatamoshPlugin>(im, "datamosh", "DatamoshNode") {
        inputs.clear();
        inputs.push_back({"source a", PinType::TEXTURE, true});
        inputs.push_back({"source b", PinType::TEXTURE, true});
    }

    void setup(int w, int h) override {
        PluginNodeWrapper<LiveDatamoshPlugin>::setup(w, h);
        auto removePin = [&](const std::string& name) {
            inputs.erase(std::remove_if(inputs.begin(), inputs.end(), [&](Pin& p) { return p.name == name; }), inputs.end());
            paramBindings.erase(std::remove_if(paramBindings.begin(), paramBindings.end(), [&](PluginNodeWrapper<LiveDatamoshPlugin>::ParamBinding& b) { return b.pinName == name; }), paramBindings.end());
        };
        removePin("Source A");
        removePin("Source B");
    }

    void update() override {
        applyParameterPins();
        
        ofTexture* texA = getConnectedTexture("source a");
        ofTexture* texB = getConnectedTexture("source b");
        
        if (!active) {
            internalFbo.begin();
            ofClear(0, 0, 0, 0);
            if (texA) {
                ofSetColor(255);
                texA->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
            }
            internalFbo.end();
        } else {
            plugin->overrideTexA = texA;
            plugin->overrideTexB = texB;
            
            plugin->update(*inputManager);
            
            internalFbo.begin();
            ofClear(0, 0, 0, 0);
            internalFbo.end();
            
            plugin->draw(internalFbo, *inputManager);
            
            plugin->overrideTexA = nullptr;
            plugin->overrideTexB = nullptr;
        }
        
        Pin* outPin = getOutputPin("out");
        if (outPin) {
            outPin->textureVal = &internalFbo.getTexture();
        }
    }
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
        
        // 4 Layers
        inputs.push_back({"in1", PinType::TEXTURE, true});
        inputs.push_back({"op1", PinType::FLOAT, true});
        inputs.push_back({"in2", PinType::TEXTURE, true});
        inputs.push_back({"op2", PinType::FLOAT, true});
        inputs.push_back({"in3", PinType::TEXTURE, true});
        inputs.push_back({"op3", PinType::FLOAT, true});
        inputs.push_back({"in4", PinType::TEXTURE, true});
        inputs.push_back({"op4", PinType::FLOAT, true});
        
        inputs.push_back({"blendMode", PinType::INT, true}); // 0: Alpha, 1: Add, 2: Screen, 3: Multiply, 4: Subtract
        inputs.back().minVal = 0.0f;
        inputs.back().maxVal = 4.0f;
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        // Defaults
        setFloatValue("op1", 1.0f);
        setFloatValue("op2", 1.0f);
        setFloatValue("op3", 1.0f);
        setFloatValue("op4", 1.0f);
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
        if (!active) {
            getOutputPin("out")->textureVal = getConnectedTexture("in1");
            return;
        }

        int blendMode = getIntValue("blendMode");

        internalFbo.begin();
        ofClear(0, 0, 0, 0);
        
        std::vector<std::string> inNames = {"in1", "in2", "in3", "in4"};
        std::vector<std::string> opNames = {"op1", "op2", "op3", "op4"};
        
        bool isFirstDrawn = true;
        
        for (int i = 0; i < 4; i++) {
            ofTexture* tex = getConnectedTexture(inNames[i]);
            if (tex) {
                float opacity = getFloatValue(opNames[i]);
                
                if (isFirstDrawn) {
                    // Always draw the very first connected layer with Alpha blending
                    // so it establishes the opaque base
                    ofEnableAlphaBlending();
                    isFirstDrawn = false;
                } else {
                    // Blend subsequent layers based on blendMode
                    if (blendMode == 1) ofEnableBlendMode(OF_BLENDMODE_ADD);
                    else if (blendMode == 2) ofEnableBlendMode(OF_BLENDMODE_SCREEN);
                    else if (blendMode == 3) ofEnableBlendMode(OF_BLENDMODE_MULTIPLY);
                    else if (blendMode == 4) ofEnableBlendMode(OF_BLENDMODE_SUBTRACT);
                    else ofEnableAlphaBlending(); // 0 is Alpha
                }
                
                ofSetColor(255, 255, 255, opacity * 255.0f);
                tex->draw(0, 0, internalFbo.getWidth(), internalFbo.getHeight());
            }
        }
        
        ofDisableAlphaBlending();
        internalFbo.end();
        
        // Set Output
        Pin* outPin = getOutputPin("out");
        if (outPin) {
            outPin->textureVal = &internalFbo.getTexture();
        }
    }
    
    void draw() override {}
};
