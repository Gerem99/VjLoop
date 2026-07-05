#include "RuttEtraPlugin.h"
#include "InputManager.h"

RuttEtraPlugin::RuttEtraPlugin() {
    name = "Rutt-Etra";
}

RuttEtraPlugin::~RuttEtraPlugin() {
}

void RuttEtraPlugin::setup(int width, int height) {
    canvasWidth = width;
    canvasHeight = height;
    
    params.setName("Rutt-Etra Controls");
    params.add(active);
    params.add(opacity);
    params.add(inputSource);
    params.add(filePath);
    params.add(filePathTrigger);
    params.add(blendMode);
    params.add(zDepth);
    params.add(yDisplacement);
    params.add(lineWidth);
    params.add(drawMode);
    params.add(resolutionX);
    params.add(resolutionY);
    params.add(displaceMode);
    params.add(vertexSmoothing);
    params.add(camDistance);
    params.add(lfoSpeed);
    params.add(lfoAmp);
    params.add(rotation);
    
    // Setup Mesh
    mesh.setMode(OF_PRIMITIVE_LINES);
    
    localVidPlayer = std::make_shared<ofVideoPlayer>();
    filePath.addListener(this, &RuttEtraPlugin::onFilePathChanged);
    filePathTrigger.addListener(this, &RuttEtraPlugin::onFilePathTriggered);

    // Setup Shader
    string vert = 
        "#version 120\n"
        "uniform sampler2DRect tex;\n"
        "uniform vec2 texSize;\n"
        "uniform float zDepth;\n"
        "uniform float yDisplacement;\n"
        "uniform int displaceMode;\n"
        "uniform float vertexSmoothing;\n"
        "uniform int drawMode;\n"
        "varying vec2 texCoordVarying;\n"
        "void main() {\n"
        "    vec2 uv = vec2(gl_MultiTexCoord0.x, 1.0 - gl_MultiTexCoord0.y) * texSize;\n"
        "    vec4 texCol = texture2DRect(tex, uv);\n"
        "    if (vertexSmoothing > 0.0) {\n"
        "        float offset = vertexSmoothing * 0.003 * max(texSize.x, texSize.y);\n"
        "        vec4 colL = texture2DRect(tex, uv + vec2(-offset, 0.0));\n"
        "        vec4 colR = texture2DRect(tex, uv + vec2(offset, 0.0));\n"
        "        vec4 colU = texture2DRect(tex, uv + vec2(0.0, -offset));\n"
        "        vec4 colD = texture2DRect(tex, uv + vec2(0.0, offset));\n"
        "        texCol = (texCol + colL + colR + colU + colD) / 5.0;\n"
        "    }\n"
        "    float displaceVal = 0.0;\n"
        "    if (displaceMode == 0) {\n"
        "        displaceVal = (texCol.r + texCol.g + texCol.b) / 3.0;\n"
        "    } else if (displaceMode == 1) {\n"
        "        displaceVal = texCol.r;\n"
        "    } else if (displaceMode == 2) {\n"
        "        displaceVal = texCol.g;\n"
        "    } else if (displaceMode == 3) {\n"
        "        displaceVal = texCol.b;\n"
        "    }\n"
        "    vec4 pos = gl_Vertex;\n"
        "    if (drawMode != 4) {\n"
        "        pos.z = displaceVal * zDepth;\n"
        "        pos.y = pos.y + displaceVal * yDisplacement;\n"
        "    }\n"
        "    gl_Position = gl_ModelViewProjectionMatrix * pos;\n"
        "    texCoordVarying = uv;\n"
        "    gl_FrontColor = texture2DRect(tex, uv);\n"
        "}\n";
    string frag = "#version 120\n varying vec4 gl_Color; void main() { gl_FragColor = gl_Color; }\n";
    ruttEtraShader.setupShaderFromSource(GL_VERTEX_SHADER, vert);
    ruttEtraShader.setupShaderFromSource(GL_FRAGMENT_SHADER, frag);
    ruttEtraShader.linkProgram();

    oscReceiver.setup(9005);

    outputFbo.allocate(width, height, GL_RGBA);
    outputFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    outputFbo.begin();
    ofClear(0, 0, 0, 0);
    outputFbo.end();
}

void RuttEtraPlugin::update(InputManager& inputManager) {
    if (!active || opacity == 0.0f) return;

    while (oscReceiver.hasWaitingMessages()) {
        ofxOscMessage m;
        oscReceiver.getNextMessage(m);
        if (m.getAddress() == "/param") {
            string name = m.getArgAsString(0);
            string valStr = m.getArgAsString(1);
            updateParameter(params, name, valStr);
        }
    }

    if (inputSource == 1 && localVidPlayer->isLoaded()) {
        if (!localVidPlayer->isPlaying()) localVidPlayer->play();
        localVidPlayer->update();
    }

    static int lastResX = -1;
    static int lastResY = -1;
    static int lastDrawMode = -1;
    
    if (resolutionX != lastResX || resolutionY != lastResY || drawMode != lastDrawMode) {
        mesh.clear();
        
        if (drawMode == 0) mesh.setMode(OF_PRIMITIVE_LINES);
        else if (drawMode == 1) mesh.setMode(OF_PRIMITIVE_POINTS);
        else if (drawMode == 2) mesh.setMode(OF_PRIMITIVE_LINES);
        else if (drawMode == 3 || drawMode == 4) mesh.setMode(OF_PRIMITIVE_TRIANGLES);
        
        int w = 1920; int h = 1080;
        int cols = std::max(2, (int)resolutionX);
        int rows = std::max(2, (int)resolutionY);
        
        for (int r = 0; r < rows; r++) {
            float y = (float)r * ((float)h / (rows - 1));
            for (int c = 0; c < cols; c++) {
                float x = (float)c * ((float)w / (cols - 1));
                mesh.addVertex(ofVec3f(x - w/2.0f, y - h/2.0f, 0));
                mesh.addTexCoord(ofVec2f(x / w, y / h));
            }
        }
        
        if (drawMode == 0) {
            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols - 1; c++) {
                    mesh.addIndex(r * cols + c);
                    mesh.addIndex(r * cols + c + 1);
                }
            }
        } else if (drawMode == 2) {
            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols; c++) {
                    if (c < cols - 1) {
                        mesh.addIndex(r * cols + c);
                        mesh.addIndex(r * cols + c + 1);
                    }
                    if (r < rows - 1) {
                        mesh.addIndex(r * cols + c);
                        mesh.addIndex((r + 1) * cols + c);
                    }
                }
            }
        } else if (drawMode == 3 || drawMode == 4) {
            for (int r = 0; r < rows - 1; r++) {
                for (int c = 0; c < cols - 1; c++) {
                    mesh.addIndex(r * cols + c);
                    mesh.addIndex(r * cols + c + 1);
                    mesh.addIndex((r + 1) * cols + c);
                    mesh.addIndex(r * cols + c + 1);
                    mesh.addIndex((r + 1) * cols + c + 1);
                    mesh.addIndex((r + 1) * cols + c);
                }
            }
        }
        
        lastResX = resolutionX;
        lastResY = resolutionY;
        lastDrawMode = drawMode;
    }
}

void RuttEtraPlugin::draw(ofFbo& renderTarget, InputManager& inputManager) {
    if (!active) return;
    
    ofTexture* currentTex = nullptr;
    if (inputSource == 0) currentTex = &inputManager.getCameraTexture();
    else if (inputSource == 1) {
        // Prefer this plugin's own locally-loaded file over the Global
        // Inputs panel's video, matching GlitchLibraryPlugin's precedence
        // (an override texture from Node Graph wiring still wins first).
        if (inputManager.overrideTex != nullptr) currentTex = &inputManager.getVideoTexture();
        else if (localVidPlayer->isLoaded()) currentTex = &localVidPlayer->getTexture();
        else if (inputManager.isVideoActive()) currentTex = &inputManager.getVideoTexture();
    }
    else if (inputSource == 2) currentTex = &inputManager.getSyphonTexture();
    else if (inputSource == 3) { // Chain - the running master composite, fed via overrideTex (see ofApp.cpp)
        if (inputManager.overrideTex != nullptr) currentTex = &inputManager.getCameraTexture();
    }

    // Render into our own cached FBO (not renderTarget directly) so
    // drawPreview() can reuse this result instead of re-running the mesh
    // and shader pass a second time just for the dashboard thumbnail.
    outputFbo.begin();
    ofClear(0, 0, 0, 0);

    if (vertexSmoothing > 0.0) {
        ofEnableSmoothing();
        ofEnableAlphaBlending();
    } else {
        ofDisableSmoothing();
    }
    
    ofVec3f currentRotation;
    float t = ofGetElapsedTimef();
    
    if (lfoAmp.get().x > 0.0f) {
        currentRotation.x = rotation.get().x + lfoAmp.get().x * sin(t * lfoSpeed.get().x);
    } else {
        currentRotation.x = rotation.get().x + t * lfoSpeed.get().x * 36.0f;
    }
    
    if (lfoAmp.get().y > 0.0f) {
        currentRotation.y = rotation.get().y + lfoAmp.get().y * sin(t * lfoSpeed.get().y);
    } else {
        currentRotation.y = rotation.get().y + t * lfoSpeed.get().y * 36.0f;
    }
    
    if (lfoAmp.get().z > 0.0f) {
        currentRotation.z = rotation.get().z + lfoAmp.get().z * sin(t * lfoSpeed.get().z);
    } else {
        currentRotation.z = rotation.get().z + t * lfoSpeed.get().z * 36.0f;
    }
    
    cam.setDistance(camDistance);
    cam.begin(ofRectangle(0, 0, outputFbo.getWidth(), outputFbo.getHeight()));
    ofRotateXDeg(currentRotation.x);
    ofRotateYDeg(currentRotation.y);
    ofRotateZDeg(currentRotation.z);
    
    ruttEtraShader.begin();
    if (currentTex && currentTex->isAllocated()) {
        ruttEtraShader.setUniformTexture("tex", *currentTex, 0);
        ruttEtraShader.setUniform2f("texSize", currentTex->getWidth(), currentTex->getHeight());
    } else {
        ruttEtraShader.setUniform2f("texSize", 1920.0f, 1080.0f);
    }
    ruttEtraShader.setUniform1f("zDepth", zDepth);
    ruttEtraShader.setUniform1f("yDisplacement", yDisplacement);
    ruttEtraShader.setUniform1i("displaceMode", displaceMode);
    ruttEtraShader.setUniform1f("vertexSmoothing", vertexSmoothing);
    ruttEtraShader.setUniform1i("drawMode", drawMode);
    
    if (drawMode == 1) {
        glPointSize(lineWidth);
        mesh.draw();
        glPointSize(1.0);
    } else if (drawMode == 0 || drawMode == 2) {
        ofSetLineWidth(lineWidth);
        mesh.draw();
        ofSetLineWidth(1.0);
    } else {
        mesh.draw();
    }
    
    ruttEtraShader.end();
    cam.end();
    outputFbo.end();

    renderTarget.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255);
    outputFbo.draw(0, 0, renderTarget.getWidth(), renderTarget.getHeight());
    renderTarget.end();
}

ofParameterGroup& RuttEtraPlugin::getParameters() {
    return params;
}

void RuttEtraPlugin::drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
    ofPushStyle();
    
    // Background
    ofSetColor(0);
    ofDrawRectangle(x, y, w, h);
    
    // Reuse the FBO draw() already rendered this frame instead of re-running
    // the full mesh + shader pass a second time just for this thumbnail.
    if (outputFbo.isAllocated()) {
        ofSetColor(255);
        outputFbo.draw(x, y, w, h);
    }

    // UI Overlay
    ofNoFill();
    ofSetColor(255, 0, 128, 200);
    ofDrawRectangle(x, y, w, h);
    ofSetColor(255);
    ofDrawBitmapString(name, x + 10, y + 20);
    ofPopStyle();
}


void RuttEtraPlugin::onFilePathChanged(string& path) {
    if (path != "") {
        localVidPlayer->loadAsync(path);
        localVidPlayer->setVolume(0);
        localVidPlayer->setLoopState(OF_LOOP_NORMAL);
        inputSource = 1; // Switch to File input so the loaded video is actually shown
    }
}

void RuttEtraPlugin::onFilePathTriggered() {
    string path = MacHelper::openFileDialog("Select Video for Rutt-Etra", {"mov", "mp4", "m4v", "avi"});
    if (path != "") {
        filePath = path;
    }
}

void RuttEtraPlugin::updateParameter(ofParameterGroup& group, const string& name, const string& valueStr) {
    if (group.contains(name)) {
        group.get(name).fromString(valueStr);
    } else {
        for (std::size_t i = 0; i < group.size(); i++) {
            if (group.getType(i) == "group") {
                updateParameter(group.getGroup(i), name, valueStr);
            }
        }
    }
}
