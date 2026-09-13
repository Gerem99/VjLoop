#pragma once

#include "Node.h"
#include "SafePostGlitch.h"

class DigitalGlitchNode : public ::Node {
public:
    ofFbo cleanFbo;
    ofFbo glitchFbo;
    ofFbo finalFbo;
    SafePostGlitch postGlitch;
    ofShader mixShader;
    bool shaderLoaded = false;
    
    DigitalGlitchNode() {
        id = "digital_glitch";
        typeName = "DigitalGlitchNode";
        
        inputs.push_back({"in", PinType::TEXTURE, true});
        inputs.push_back({"mask", PinType::TEXTURE, true});
        inputs.push_back({"mix", PinType::FLOAT, true});
        setFloatValue("mix", 1.0f);
        
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        std::vector<std::string> fxNames = {
            "convergence", "glow", "shaker", "cutslider", "twist",
            "outline", "noise", "slitscan", "swell", "invert"
        };
        
        for (const auto& fx : fxNames) {
            inputs.push_back({fx, PinType::INT, true});
            inputs.back().isToggle = true;
            setIntValue(fx, 0);
        }
    }
    
    void loadMixShader() {
        if (shaderLoaded) return;
        string fragShaderSrc = R"(
            #version 120
            #extension GL_ARB_texture_rectangle : enable
            
            uniform sampler2DRect cleanTex;
            uniform sampler2DRect glitchTex;
            uniform sampler2DRect maskTex;
            uniform float mixAmount;
            uniform bool useMask;
            uniform vec2 texRes;
            uniform vec2 maskRes;
            
            void main() {
                vec2 st = gl_TexCoord[0].st;
                vec4 clean = texture2DRect(cleanTex, st);
                vec4 glitch = texture2DRect(glitchTex, st);
                
                float maskVal = 1.0;
                if (useMask) {
                    vec2 maskUV = (st / texRes) * maskRes;
                    maskVal = texture2DRect(maskTex, maskUV).r;
                }
                
                vec4 result = mix(clean, glitch, maskVal * mixAmount);
                result.a = clean.a > 0.0 ? clean.a : 1.0;
                gl_FragColor = result;
            }
        )";
        
        shaderLoaded = mixShader.setupShaderFromSource(GL_FRAGMENT_SHADER, fragShaderSrc);
        if (shaderLoaded) shaderLoaded = mixShader.linkProgram();
    }
    
    void setup(int w, int h) override {
        cleanFbo.allocate(w, h, GL_RGBA);
        glitchFbo.allocate(w, h, GL_RGBA);
        finalFbo.allocate(w, h, GL_RGBA);
        postGlitch.setup(&glitchFbo);
        loadMixShader();
    }
    
    void update() override {
        ofTexture* inTex = getConnectedTexture("in");
        if (!inTex || !inTex->isAllocated()) {
            getOutputPin("out")->textureVal = nullptr;
            return;
        }
        
        int inW = inTex->getWidth();
        int inH = inTex->getHeight();
        if (!glitchFbo.isAllocated() || glitchFbo.getWidth() != inW || glitchFbo.getHeight() != inH) {
            cleanFbo.allocate(inW, inH, GL_RGBA);
            glitchFbo.allocate(inW, inH, GL_RGBA);
            finalFbo.allocate(inW, inH, GL_RGBA);
            postGlitch.setup(&glitchFbo);
        }
        
        if (!shaderLoaded) {
            loadMixShader();
        }
        
        // Cache clean input
        cleanFbo.begin();
        ofClear(0, 0, 0, 255);
        ofSetColor(255);
        inTex->draw(0, 0);
        cleanFbo.end();
        
        // Draw to glitch FBO
        glitchFbo.begin();
        ofClear(0, 0, 0, 255);
        ofSetColor(255);
        inTex->draw(0, 0);
        glitchFbo.end();
        
        postGlitch.setFx(OFXPOSTGLITCH_CONVERGENCE, getIntValue("convergence") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_GLOW, getIntValue("glow") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_SHAKER, getIntValue("shaker") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_CUTSLIDER, getIntValue("cutslider") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_TWIST, getIntValue("twist") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_OUTLINE, getIntValue("outline") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_NOISE, getIntValue("noise") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_SLITSCAN, getIntValue("slitscan") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_SWELL, getIntValue("swell") > 0);
        postGlitch.setFx(OFXPOSTGLITCH_INVERT, getIntValue("invert") > 0);
        
        postGlitch.generateFx();
        
        // Final mix pass
        ofTexture* maskTex = getConnectedTexture("mask");
        float mixAmount = getFloatValue("mix");
        
        finalFbo.begin();
        ofClear(0, 0, 0, 255);
        ofSetColor(255);
        
        if (shaderLoaded) {
            mixShader.begin();
            mixShader.setUniformTexture("cleanTex", cleanFbo.getTexture(), 0);
            mixShader.setUniformTexture("glitchTex", glitchFbo.getTexture(), 1);
            if (maskTex && maskTex->isAllocated()) {
                mixShader.setUniformTexture("maskTex", *maskTex, 2);
                mixShader.setUniform1i("useMask", 1);
                mixShader.setUniform2f("maskRes", maskTex->getWidth(), maskTex->getHeight());
            } else {
                mixShader.setUniform1i("useMask", 0);
                mixShader.setUniform2f("maskRes", 1.0, 1.0);
            }
            mixShader.setUniform1f("mixAmount", mixAmount);
            mixShader.setUniform2f("texRes", cleanFbo.getWidth(), cleanFbo.getHeight());
            
            cleanFbo.draw(0, 0);
            mixShader.end();
        } else {
            glitchFbo.draw(0, 0);
        }
        finalFbo.end();
        
        getOutputPin("out")->textureVal = &finalFbo.getTexture();
    }
};
