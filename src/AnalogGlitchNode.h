#pragma once

#include "Node.h"
#include "ofMain.h"

class AnalogGlitchNode : public ::Node {
public:
    ofFbo fbo;
    ofShader v002Shader;
    ofTexture noiseTexture;
    
    ofFbo glitchProcFbo;
    ofTexture fboJpegTexture;
    ofBuffer fboJpegBuffer;
    ofPixels fboPixels;
    
    ofMesh gridMesh;
    ofMesh displacedMesh;
    const int gridCols = 40;
    const int gridRows = 30;

    std::vector<ofFbo> slitscanBuffer;
    int slitscanBufferIndex = 0;
    const int maxSlitscanHistory = 60;
    
    AnalogGlitchNode() {
        id = "analog_glitch";
        typeName = "AnalogGlitchNode";
        
        inputs.push_back({"in", PinType::TEXTURE, true});
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        inputs.push_back({"v002_enable", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("v002_enable", 0);
        
        inputs.push_back({"v002_bars", PinType::FLOAT, true});
        inputs.back().maxVal = 1.0f;
        setFloatValue("v002_bars", 0.1f);
        
        inputs.push_back({"v002_dist", PinType::FLOAT, true});
        inputs.back().maxVal = 1.0f;
        setFloatValue("v002_dist", 0.1f);
        
        inputs.push_back({"vsync", PinType::FLOAT, true});
        inputs.back().maxVal = 5.0f;
        setFloatValue("vsync", 0.1f);
        
        inputs.push_back({"hsync", PinType::FLOAT, true});
        inputs.back().maxVal = 5.0f;
        setFloatValue("hsync", 0.1f);
        
        inputs.push_back({"jpeg_corrupt", PinType::FLOAT, true});
        inputs.back().maxVal = 0.05f;
        setFloatValue("jpeg_corrupt", 0.0f);
        
        inputs.push_back({"mesh_displace", PinType::FLOAT, true});
        inputs.back().maxVal = 200.0f;
        setFloatValue("mesh_displace", 0.0f);
        
        inputs.push_back({"slitscan_enable", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("slitscan_enable", 0);
        
        inputs.push_back({"slit_delay", PinType::INT, true});
        inputs.back().minVal = 1;
        inputs.back().maxVal = 5;
        setIntValue("slit_delay", 1);
        
        inputs.push_back({"slit_height", PinType::INT, true});
        inputs.back().minVal = 1;
        inputs.back().maxVal = 50;
        setIntValue("slit_height", 10);
    }
    
    void setup(int w, int h) override {
        fbo.allocate(w, h, GL_RGBA);
        glitchProcFbo.allocate(w/2, h/2, GL_RGBA);
        
        ofPixels noisePix;
        noisePix.allocate(256, 256, OF_PIXELS_RGBA);
        for(int i = 0; i < noisePix.size(); i++) {
            noisePix[i] = ofRandom(0, 255);
        }
        noiseTexture.allocate(noisePix);
        
        v002Shader.load("Shaders/v002_analog");
        
        // Build Mesh
        gridMesh.clear();
        gridMesh.setMode(OF_PRIMITIVE_TRIANGLES);
        float stepX = (float)w / gridCols;
        float stepY = (float)h / gridRows;
        for (int y = 0; y <= gridRows; y++) {
            for (int x = 0; x <= gridCols; x++) {
                gridMesh.addVertex(ofVec3f(x * stepX, y * stepY, 0));
                gridMesh.addTexCoord(ofVec2f(x * stepX, y * stepY));
            }
        }
        for (int y = 0; y < gridRows; y++) {
            for (int x = 0; x < gridCols; x++) {
                int i1 = x + y * (gridCols + 1);
                int i2 = x + 1 + y * (gridCols + 1);
                int i3 = x + (y + 1) * (gridCols + 1);
                int i4 = x + 1 + (y + 1) * (gridCols + 1);
                gridMesh.addIndex(i1); gridMesh.addIndex(i2); gridMesh.addIndex(i3);
                gridMesh.addIndex(i2); gridMesh.addIndex(i4); gridMesh.addIndex(i3);
            }
        }
        
        slitscanBuffer.clear();
        for(int i = 0; i < maxSlitscanHistory; i++) {
            ofFbo sb;
            sb.allocate(w/2, h/2, GL_RGBA);
            sb.begin(); ofClear(0, 0, 0, 0); sb.end();
            slitscanBuffer.push_back(sb);
        }
    }
    
    void update() override {
        ofTexture* inTex = getConnectedTexture("in");
        if (!inTex || !inTex->isAllocated()) {
            getOutputPin("out")->textureVal = nullptr;
            return;
        }
        
        int w = fbo.getWidth();
        int h = fbo.getHeight();
        
        if (w != inTex->getWidth() || h != inTex->getHeight()) {
            fbo.allocate(inTex->getWidth(), inTex->getHeight(), GL_RGBA);
            setup(inTex->getWidth(), inTex->getHeight());
            w = inTex->getWidth();
            h = inTex->getHeight();
        }
        
        // 1. v002 Analog
        fbo.begin();
        ofClear(0, 0, 0, 0);
        ofSetColor(255);
        if (getIntValue("v002_enable") > 0) {
            v002Shader.begin();
            v002Shader.setUniformTexture("tex0", *inTex, 0);
            v002Shader.setUniformTexture("tex1", noiseTexture, 1);
            v002Shader.setUniform2f("texdim0", (float)w, (float)h);
            v002Shader.setUniform1f("barsamount", getFloatValue("v002_bars"));
            v002Shader.setUniform1f("distortion", getFloatValue("v002_dist"));
            v002Shader.setUniform1i("resolution", 0);
            v002Shader.setUniform1f("vsync", ofGetElapsedTimef() * getFloatValue("vsync"));
            v002Shader.setUniform1f("hsync", ofGetElapsedTimef() * getFloatValue("hsync"));
            inTex->draw(0, 0);
            v002Shader.end();
        } else {
            inTex->draw(0, 0);
        }
        fbo.end();
        
        // 2. FBO/Mesh Jpeg Glitch
        float meshDisp = getFloatValue("mesh_displace");
        float jpegCorrupt = getFloatValue("jpeg_corrupt");
        bool useMesh = meshDisp > 0.01f;
        bool useJpeg = jpegCorrupt > 0.001f || useMesh;
        
        if (useJpeg) {
            if (useMesh) {
                fbo.readToPixels(fboPixels);
            } else {
                glitchProcFbo.begin();
                ofClear(0, 0, 0, 0);
                ofSetColor(255);
                fbo.draw(0, 0, glitchProcFbo.getWidth(), glitchProcFbo.getHeight());
                glitchProcFbo.end();
                glitchProcFbo.readToPixels(fboPixels);
            }
            
            ofSaveImage(fboPixels, fboJpegBuffer, OF_IMAGE_FORMAT_JPEG, OF_IMAGE_QUALITY_LOW);
            
            if (jpegCorrupt > 0.001f) {
                char* data = fboJpegBuffer.getData();
                size_t size = fboJpegBuffer.size();
                size_t safeOffset = 600;
                for (size_t i = 2; i + 3 < size; i++) {
                    if ((unsigned char)data[i] == 0xFF && (unsigned char)data[i + 1] == 0xDA) {
                        int segLen = ((unsigned char)data[i + 2] << 8) | (unsigned char)data[i + 3];
                        safeOffset = std::max(safeOffset, i + 2 + (size_t)segLen);
                        break;
                    }
                }
                if (safeOffset < size) {
                    for (size_t i = safeOffset; i < size - 2; i++) {
                        if (ofRandom(1.0f) < jpegCorrupt) {
                            data[i] = (char)ofRandom(0, 256);
                        }
                    }
                }
            }
            
            ofLoadImage(fboJpegTexture, fboJpegBuffer);
            fboJpegTexture.setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
            
            fbo.begin();
            ofClear(0, 0, 0, 0);
            ofSetColor(255);
            if (useMesh) {
                displacedMesh = gridMesh;
                float time = ofGetElapsedTimef() * 1.0f;
                float scale = 0.02f;
                auto& vertices = displacedMesh.getVertices();
                for (size_t i = 0; i < vertices.size(); i++) {
                    float xVal = vertices[i].x;
                    float yVal = vertices[i].y;
                    float noiseX = ofSignedNoise(xVal * scale, yVal * scale, time);
                    float noiseY = ofSignedNoise(xVal * scale + 100.0f, yVal * scale + 100.0f, time);
                    vertices[i].x += noiseX * meshDisp;
                    vertices[i].y += noiseY * meshDisp;
                }
                fboJpegTexture.bind();
                displacedMesh.draw();
                fboJpegTexture.unbind();
            } else {
                fboJpegTexture.draw(0, 0, w, h);
            }
            fbo.end();
        }
        
        // 3. Temporal Slitscan
        slitscanBuffer[slitscanBufferIndex].begin();
        ofClear(0, 0, 0, 0);
        ofSetColor(255);
        fbo.draw(0, 0, w/2, h/2);
        slitscanBuffer[slitscanBufferIndex].end();
        slitscanBufferIndex = (slitscanBufferIndex + 1) % maxSlitscanHistory;
        
        if (getIntValue("slitscan_enable") > 0) {
            fbo.begin();
            ofClear(0, 0, 0, 0);
            ofSetColor(255);
            int sh = getIntValue("slit_height");
            if (sh < 1) sh = 1;
            int sdelay = getIntValue("slit_delay");
            for (int y = 0; y < h; y += sh) {
                int frameOffset = (y / sh) * sdelay;
                int targetIdx = (slitscanBufferIndex - 1 - frameOffset + maxSlitscanHistory) % maxSlitscanHistory;
                slitscanBuffer[targetIdx].getTexture().drawSubsection(0, y, w, sh, 0, y / 2.0f, w / 2.0f, sh / 2.0f);
            }
            fbo.end();
        }
        
        getOutputPin("out")->textureVal = &fbo.getTexture();
    }
};
