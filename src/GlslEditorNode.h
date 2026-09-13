#pragma once
#include "Node.h"

class GlslEditorNode : public Node {
public:
    ofShader shader;
    ofFbo fbo;
    std::string shaderSource;
    std::string compileErrorMessage = "";
    bool compileSuccess = false;
    
    GlslEditorNode() {
        id = "glsl";
        typeName = "GlslEditorNode";
        
        inputs.push_back({"in", PinType::TEXTURE, true});
        inputs.push_back({"param1", PinType::FLOAT, true});
        inputs.push_back({"param2", PinType::FLOAT, true});
        inputs.push_back({"param3", PinType::FLOAT, true});
        
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        // Default param values
        setFloatValue("param1", 0.5f);
        setFloatValue("param2", 0.5f);
        setFloatValue("param3", 0.5f);
        
        // Setup initial default shader source
        shaderSource = 
            "#version 120\n"
            "uniform sampler2DRect tex;\n"
            "uniform vec2 resolution;\n"
            "uniform float time;\n"
            "uniform float param1;\n"
            "uniform float param2;\n"
            "uniform float param3;\n"
            "\n"
            "void main() {\n"
            "    // sampler2DRect: coords are in pixels, 0..resolution.\n"
            "    // Divide by resolution if you want 0..1 normalized coords.\n"
            "    vec2 uv = gl_TexCoord[0].st;\n"
            "    // Simple horizontal wave displacement\n"
            "    float wave = sin(uv.y * 0.05 + time * param1 * 10.0) * param2 * 50.0;\n"
            "    vec2 displacedUv = uv + vec2(wave * param3, 0.0);\n"
            "    vec4 color = texture2DRect(tex, displacedUv);\n"
            "    gl_FragColor = color;\n"
            "}\n";
    }
    
    void setup(int w, int h) override {
        fbo.allocate(w, h, GL_RGBA);
        fbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        
        fbo.begin();
        ofClear(0, 0, 0, 0);
        fbo.end();
        
        compileShader();
    }
    
    void update() override {}
    
    void draw() override {
        ofTexture* inputTex = getConnectedTexture("in");

        if (!active) {
            getOutputPin("out")->textureVal = inputTex;
            return;
        }

        fbo.begin();
        ofClear(0, 0, 0, 0);
        
        if (compileSuccess) {
            shader.begin();
            
            if (inputTex && inputTex->isAllocated()) {
                shader.setUniformTexture("tex", *inputTex, 0);
            }
            
            shader.setUniform2f("resolution", fbo.getWidth(), fbo.getHeight());
            shader.setUniform1f("time", ofGetElapsedTimef());
            shader.setUniform1f("param1", getFloatValue("param1"));
            shader.setUniform1f("param2", getFloatValue("param2"));
            shader.setUniform1f("param3", getFloatValue("param3"));
            
            ofSetColor(255);
            if (inputTex && inputTex->isAllocated()) {
                inputTex->draw(0, 0, fbo.getWidth(), fbo.getHeight());
            } else {
                // If no input is connected, we must manually supply texcoords for the shader
                float w = fbo.getWidth();
                float h = fbo.getHeight();
                glBegin(GL_QUADS);
                glTexCoord2f(0, 0); glVertex2f(0, 0);
                glTexCoord2f(w, 0); glVertex2f(w, 0);
                glTexCoord2f(w, h); glVertex2f(w, h);
                glTexCoord2f(0, h); glVertex2f(0, h);
                glEnd();
            }

            shader.end();
        } else if (inputTex && inputTex->isAllocated()) {
            // Passthrough if compile failed
            ofSetColor(255);
            inputTex->draw(0, 0, fbo.getWidth(), fbo.getHeight());
        }
        fbo.end();
        
        getOutputPin("out")->textureVal = &fbo.getTexture();
    }
    
    void drawNodeOverlay(float x, float y, float w, float h) override {
        if (!compileSuccess && !compileErrorMessage.empty()) {
            ofSetColor(255, 0, 0);
            ofDrawBitmapString("COMPILE ERROR!", x + 10, y + h - 15);
        }
    }
    
    bool compileShader() {
        ofShader newShader;
        
        std::string vertexSource = 
            "#version 120\n"
            "void main() {\n"
            "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
            "    gl_TexCoord[0] = gl_MultiTexCoord0;\n"
            "    gl_FrontColor = gl_Color;\n"
            "}\n";
            
        bool vOk = newShader.setupShaderFromSource(GL_VERTEX_SHADER, vertexSource);
        bool fOk = newShader.setupShaderFromSource(GL_FRAGMENT_SHADER, shaderSource);
        
        if (vOk && fOk && newShader.linkProgram()) {
            shader = newShader;
            compileSuccess = true;
            compileErrorMessage = "";
            return true;
        } else {
            compileSuccess = false;
            compileErrorMessage = "Shader compilation failed! Check logs.";
            return false;
        }
    }
};
