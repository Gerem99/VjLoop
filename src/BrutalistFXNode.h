#pragma once
#include "Node.h"

class BrutalistFXNode : public Node {
public:
    ofShader shader;
    ofFbo fbo;
    
    BrutalistFXNode() {
        id = "fx";
        typeName = "BrutalistFXNode";
        
        inputs.push_back({"in", PinType::TEXTURE, true});
        inputs.push_back({"pixelSort", PinType::FLOAT, true});
        inputs.push_back({"scanlines", PinType::FLOAT, true});
        inputs.push_back({"vhsJitter", PinType::FLOAT, true});
        
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        setFloatValue("pixelSort", 0.0f);
        setFloatValue("scanlines", 0.0f);
        setFloatValue("vhsJitter", 0.0f);
    }
    
    void setup(int w, int h) override {
        fbo.allocate(w, h, GL_RGBA);
        fbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        
        fbo.begin();
        ofClear(0, 0, 0, 0);
        fbo.end();
        
        // Compile FX Shader
        std::string vert = 
            "#version 120\n"
            "void main() {\n"
            "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
            "    gl_TexCoord[0] = gl_MultiTexCoord0;\n"
            "    gl_FrontColor = gl_Color;\n"
            "}\n";
            
        std::string frag = 
            "#version 120\n"
            "uniform sampler2DRect tex;\n"
            "uniform vec2 resolution;\n"
            "uniform float time;\n"
            "uniform float pixelSort;\n"
            "uniform float scanlines;\n"
            "uniform float vhsJitter;\n"
            "\n"
            "// Pseudo-random noise\n"
            "float rand(vec2 co) {\n"
            "    return fract(sin(dot(co.xy ,vec2(12.9898,78.233))) * 43758.5453);\n"
            "}\n"
            "\n"
            "void main() {\n"
            "    // Rect texture coords are already in pixels - do NOT scale by resolution\n"
            "    vec2 uv = gl_TexCoord[0].st;\n"
            "    \n"
            "    // 1. VHS Jitter (horizontal tearing)\n"
            "    if (vhsJitter > 0.0) {\n"
            "        float jitterStrength = vhsJitter * 25.0;\n"
            "        float noiseVal = rand(vec2(time * 15.0, uv.y * 0.01));\n"
            "        if (noiseVal > 0.98 - vhsJitter * 0.15) {\n"
            "            uv.x += (rand(vec2(time, uv.y)) - 0.5) * jitterStrength;\n"
            "        }\n"
            "        // Wave jitter\n"
            "        uv.x += sin(uv.y * 0.05 + time * 20.0) * vhsJitter * 3.0;\n"
            "    }\n"
            "    \n"
            "    // 2. Pixel Sort approximation (streaked smearing based on threshold)\n"
            "    if (pixelSort > 0.0) {\n"
            "        float sortLimit = 28.0 * pixelSort;\n"
            "        vec4 currentCol = texture2DRect(tex, uv);\n"
            "        float currentBrightness = (currentCol.r + currentCol.g + currentCol.b) / 3.0;\n"
            "        \n"
            "        if (currentBrightness > 0.35) {\n"
            "            float searchOffset = 0.0;\n"
            "            for (float i = 1.0; i < 28.0; i += 1.0) {\n"
            "                if (i > sortLimit) break;\n"
            "                vec2 checkUv = uv - vec2(0.0, i);\n"
            "                vec4 checkCol = texture2DRect(tex, checkUv);\n"
            "                float checkBrightness = (checkCol.r + checkCol.g + checkCol.b) / 3.0;\n"
            "                if (checkBrightness > 0.35) {\n"
            "                    searchOffset = i;\n"
            "                } else {\n"
            "                    break;\n"
            "                }\n"
            "            }\n"
            "            uv.y -= searchOffset;\n"
            "        }\n"
            "    }\n"
            "    \n"
            "    // Chromatic aberration (RGB splitting)\n"
            "    float split = 1.0 + vhsJitter * 10.0;\n"
            "    vec4 rCol = texture2DRect(tex, uv + vec2(split, 0.0));\n"
            "    vec4 gCol = texture2DRect(tex, uv);\n"
            "    vec4 bCol = texture2DRect(tex, uv - vec2(split, 0.0));\n"
            "    vec4 finalCol = vec4(rCol.r, gCol.g, bCol.b, 1.0);\n"
            "    \n"
            "    // 3. Scanlines\n"
            "    if (scanlines > 0.0) {\n"
            "        float scanlineMultiplier = sin(uv.y * 1.5) * 0.2 * scanlines;\n"
            "        finalCol.rgb -= scanlineMultiplier;\n"
            "    }\n"
            "    \n"
            "    gl_FragColor = finalCol;\n"
            "}\n";
            
        shader.setupShaderFromSource(GL_VERTEX_SHADER, vert);
        shader.setupShaderFromSource(GL_FRAGMENT_SHADER, frag);
        shader.linkProgram();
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
        if (inputTex && inputTex->isAllocated()) {
            shader.begin();
            shader.setUniformTexture("tex", *inputTex, 0);
            shader.setUniform2f("resolution", fbo.getWidth(), fbo.getHeight());
            shader.setUniform1f("time", ofGetElapsedTimef());
            shader.setUniform1f("pixelSort", getFloatValue("pixelSort"));
            shader.setUniform1f("scanlines", getFloatValue("scanlines"));
            shader.setUniform1f("vhsJitter", getFloatValue("vhsJitter"));
            
            ofSetColor(255);
            inputTex->draw(0, 0, fbo.getWidth(), fbo.getHeight());
            
            shader.end();
        }
        fbo.end();
        
        getOutputPin("out")->textureVal = &fbo.getTexture();
    }
};
