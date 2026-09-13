#include "GlitchLibraryPlugin.h"
#include "InputManager.h"

GlitchLibraryPlugin::GlitchLibraryPlugin() {
    name = "Glitch Library";
    active = true;
}

GlitchLibraryPlugin::~GlitchLibraryPlugin() {
}

void GlitchLibraryPlugin::setup(int width, int height) {
    // FBO Allocation
    ofFboSettings s;
    s.width = width;
    s.height = height;
    s.internalformat = GL_RGB;
    
    combinedInputFbo.allocate(s);
    combinedInputFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    processedFbo.allocate(s);
    processedFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    maskedFbo.allocate(s);
    maskedFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    cleanInputFbo.allocate(s);
    cleanInputFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    finalFbo.allocate(s);
    finalFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);

    ofFboSettings halfS = s;
    halfS.width = std::max(1, width / 2);
    halfS.height = std::max(1, height / 2);
    glitchProcFbo.allocate(halfS);
    glitchProcFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);

    motionMaskTex.allocate(160, 120, GL_LUMINANCE);
    motionMaskTex.setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    motionMaskPixels.allocate(160, 120, OF_PIXELS_GRAY);
    fboPixels.allocate(width, height, OF_PIXELS_RGB);
    lowResPixels.allocate(160, 120, OF_PIXELS_RGB);
    currentGray.allocate(160, 120, OF_PIXELS_GRAY);

    // ofxPostGlitch setup
    postGlitch = std::make_unique<SafePostGlitch>();
    postGlitch->setup(&combinedInputFbo);
    for (int i = 0; i < 17; i++) {
        postGlitch->setFx((ofxPostGlitchType)i, false);
    }

    // Parameters Setup
    allParameters.setName(name);
    allParameters.add(active);
    allParameters.add(opacity);
    allParameters.add(inputSource);
    allParameters.add(blendMode);
    allParameters.add(filePath);
    allParameters.add(filePathTrigger);

    // Initialize Local Player
    localVidPlayer = std::make_shared<ofVideoPlayer>();
    filePath.addListener(this, &GlitchLibraryPlugin::onFilePathChanged);
    filePathTrigger.addListener(this, &GlitchLibraryPlugin::onFilePathTriggered);

    // 1. Mixer Group
    mixerGroup.setName("System Mixer");
    glitchChaos.set("Chaos Master", 0.0f, 0.0f, 1.0f);
    glitchAmount.set("Glitch Amount", 0.0f, 0.0f, 1.0f);
    reactiveMode.set("Reactive Mode", false);
    
    mixerGroup.add(glitchChaos);
    mixerGroup.add(glitchAmount);
    mixerGroup.add(reactiveMode);
    
    // Syphon Input and Camera/File parameters removed (managed by InputManager)

    // Reactive Group
    reactiveGroup.setName("Reactive Mapping");
    motionThreshold.set("Motion Threshold", 0.01f, 0.0f, 0.1f);
    showDebug.set("Show Debug", false);
    ultraLowThreshold.set("Ultra-Low Trigger Level", 0.05f, 0.0f, 1.0f);
    lowThreshold.set("Low Trigger Level", 0.20f, 0.0f, 1.0f);
    medThreshold.set("Med Trigger Level", 0.40f, 0.0f, 1.0f);
    highThreshold.set("High Trigger Level", 0.65f, 0.0f, 1.0f);
    extremeThreshold.set("Extreme Trigger Level", 0.85f, 0.0f, 1.0f);
    enableMask.set("Enable Motion Mask", false);
    maskMotionOnly.set("Mask: Motion Only", true);
    
    reactiveGroup.add(motionThreshold);
    reactiveGroup.add(showDebug);
    reactiveGroup.add(enableMask);
    reactiveGroup.add(maskMotionOnly);
    reactiveGroup.add(ultraLowThreshold);
    reactiveGroup.add(lowThreshold);
    reactiveGroup.add(medThreshold);
    reactiveGroup.add(highThreshold);
    mixerGroup.add(extremeThreshold);
    mixerGroup.add(reactiveGroup);

    allParameters.add(mixerGroup);


    // 2. Engines Group
    ofParameterGroup enginesGroup;
    enginesGroup.setName("Glitch Engines");

    slicerGroup.setName("Slicer & Slitscan");
    enableTemporalSlitscan.set("Enable Slitscan", false);
    slitscanDelay.set("Delay (Frames)", 1, 1, 5);
    sliceHeight.set("Slice Height (px)", 4, 1, 30);
    slideSpeed.set("Slicer Speed", 1.0f, 0.0f, 10.0f);
    slicerTimewarp.set("Slicer Timewarp", 1.0f, 0.0f, 5.0f);
    slicerGroup.add(enableTemporalSlitscan);
    slicerGroup.add(slitscanDelay);
    slicerGroup.add(sliceHeight);
    slicerGroup.add(slideSpeed);
    slicerGroup.add(slicerTimewarp);
    enginesGroup.add(slicerGroup);

    v002Group.setName("v002 Analog");
    enableV002.set("Enable v002", false);
    v002Bars.set("Bars Amount", 0.5f, 0.0f, 1.0f);
    v002Distortion.set("Sync Distortion", 0.5f, 0.0f, 1.0f);
    v002Resolution.set("Scanline Res", 4, 1, 20);
    v002Vsync.set("Vsync Roll", 0.0f, 0.0f, 2.0f);
    v002Hsync.set("Hsync Roll", 0.0f, 0.0f, 2.0f);
    v002Group.add(enableV002);
    v002Group.add(v002Bars);
    v002Group.add(v002Distortion);
    v002Group.add(v002Resolution);
    v002Group.add(v002Vsync);
    v002Group.add(v002Hsync);
    enginesGroup.add(v002Group);

    fboGlitchGroup.setName("FBO Glitch Settings");
    enableFboGlitch.set("Enable FBO Glitch", false);
    fboJpegQuality.set("JPEG Quality", 50, 1, 100);
    fboJpegCorruption.set("Corruption Prob", 0.001f, 0.0001f, 0.05f);
    fboJpegOffset.set("Header Safety Offset", 800, 600, 3000);
    enableMeshGlitch.set("Enable Mesh Glitch", false);
    meshDisplace.set("Displace Strength", 20.0f, 0.0f, 150.0f);
    meshNoiseSpeed.set("Noise Speed", 1.0f, 0.0f, 5.0f);
    meshNoiseScale.set("Noise Scale/Freq", 0.01f, 0.001f, 0.1f);

    fboGlitchGroup.add(enableFboGlitch);
    fboGlitchGroup.add(fboJpegQuality);
    fboGlitchGroup.add(fboJpegCorruption);
    fboGlitchGroup.add(fboJpegOffset);
    fboGlitchGroup.add(enableMeshGlitch);
    fboGlitchGroup.add(meshDisplace);
    fboGlitchGroup.add(meshNoiseSpeed);
    fboGlitchGroup.add(meshNoiseScale);
    enginesGroup.add(fboGlitchGroup);
    
    allParameters.add(enginesGroup);

    // 3. Color Group
    colorGlitchGroup.setName("Reactive Color Settings");
    lowRedRaise.set("Low: Red Boost", false);
    lowGreenRaise.set("Low: Green Boost", false);
    lowBlueRaise.set("Low: Blue Boost", false);
    medRedInvert.set("Med: Red Invert", false);
    medGreenInvert.set("Med: Green Invert", false);
    medBlueInvert.set("Med: Blue Invert", false);
    contrastIntensity.set("Contrast Intensity", 20.0f, 1.0f, 40.0f);
    
    colorGlitchGroup.add(lowRedRaise);
    colorGlitchGroup.add(lowGreenRaise);
    colorGlitchGroup.add(lowBlueRaise);
    colorGlitchGroup.add(medRedInvert);
    colorGlitchGroup.add(medGreenInvert);
    colorGlitchGroup.add(medBlueInvert);
    colorGlitchGroup.add(contrastIntensity);
    
    allParameters.add(colorGlitchGroup);

    // Slitscan buffer allocation
    slitscanBuffer.clear();
    for(int i = 0; i < maxSlitscanHistory; i++) {
        ofFbo fbo;
        fbo.allocate(width / 2, height / 2, GL_RGB);
        fbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        slitscanBuffer.push_back(fbo);
    }

    // Load shaders
    v002Shader.load("Shaders/v002_analog");
    maskShader.load("Shaders/mask");

    // Syphon Setup removed (managed by InputManager)

    // Mesh Grid Geometry
    gridMesh.clear();
    gridMesh.setMode(OF_PRIMITIVE_TRIANGLES);
    
    float cellW = (float)width / gridCols;
    float cellH = (float)height / gridRows;
    
    for (int r = 0; r <= gridRows; r++) {
        for (int c = 0; c <= gridCols; c++) {
            float x = c * cellW;
            float y = r * cellH;
            gridMesh.addVertex(ofVec3f(x, y, 0.0f));
            gridMesh.addTexCoord(ofVec2f(x, y));
        }
    }
    
    for (int r = 0; r < gridRows; r++) {
        for (int c = 0; c < gridCols; c++) {
            int i0 = r * (gridCols + 1) + c;
            int i1 = i0 + 1;
            int i2 = i0 + (gridCols + 1);
            int i3 = i2 + 1;
            
            gridMesh.addIndex(i0);
            gridMesh.addIndex(i1);
            gridMesh.addIndex(i2);
            
            gridMesh.addIndex(i1);
            gridMesh.addIndex(i3);
            gridMesh.addIndex(i2);
        }
    }
    displacedMesh = gridMesh;

    // Generate noise texture
    ofPixels noisePixels;
    noisePixels.allocate(width, height, OF_IMAGE_GRAYSCALE);
    for(int y = 0; y < height; y++) {
        unsigned char noiseVal = ofRandom(0, 255);
        for(int x = 0; x < width; x++) {
            float barWave = sin(x * 0.05f) * 127.0f + 128.0f;
            noisePixels.setColor(x, y, ofColor((noiseVal + barWave) / 2));
        }
    }
    noiseTexture.loadData(noisePixels);
}

void GlitchLibraryPlugin::update(InputManager& inputManager) {
    if (!active || opacity == 0.0f) return;

    // Master Chaos Modulation
    float chaos = glitchChaos.get();
    if (chaos > 0.0f) {
        glitchAmount.set(std::max(glitchAmount.get(), chaos));
    }

    if (inputSource == 1 && localVidPlayer->isLoaded()) {
        if (!localVidPlayer->isPlaying()) localVidPlayer->play();
        localVidPlayer->update();
    }

    // Mix sources into combinedInputFbo based on inputSource
    combinedInputFbo.begin();
    ofClear(0, 0, 0, 0); // Clear with transparency
    
    if (inputSource == 0) { // Cam
        if (inputManager.isCameraActive()) {
            inputManager.getCameraTexture().draw(0, 0, combinedInputFbo.getWidth(), combinedInputFbo.getHeight());
        }
    } else if (inputSource == 1) { // File
        if (inputManager.overrideTex != nullptr) {
            inputManager.getVideoTexture().draw(0, 0, combinedInputFbo.getWidth(), combinedInputFbo.getHeight());
        } else if (localVidPlayer->isLoaded()) {
            localVidPlayer->getTexture().draw(0, 0, combinedInputFbo.getWidth(), combinedInputFbo.getHeight());
        } else if (inputManager.isVideoActive()) {
            inputManager.getVideoTexture().draw(0, 0, combinedInputFbo.getWidth(), combinedInputFbo.getHeight());
        }
    } else if (inputSource == 2) { // Syphon
        if (inputManager.isSyphonActive()) {
            inputManager.getSyphonTexture().draw(0, 0, combinedInputFbo.getWidth(), combinedInputFbo.getHeight());
        }
    } else if (inputSource == 3) { // Chain - the running master composite, fed via overrideTex (see ofApp.cpp)
        if (inputManager.overrideTex != nullptr) {
            inputManager.getCameraTexture().draw(0, 0, combinedInputFbo.getWidth(), combinedInputFbo.getHeight());
        }
    }

    combinedInputFbo.end();

    cleanInputFbo.begin();
    ofClear(0, 0, 0, 255);
    ofSetColor(255);
    combinedInputFbo.draw(0, 0);
    cleanInputFbo.end();

    if (reactiveMode || showDebug.get() || enableMask.get()) {
        combinedInputFbo.readToPixels(fboPixels);
        fboPixels.resizeTo(lowResPixels);
        
        unsigned char* src = lowResPixels.getData();
        unsigned char* dst = currentGray.getData();
        for(int i = 0; i < 160 * 120; i++) {
            dst[i] = (src[i * 3] + src[i * 3 + 1] + src[i * 3 + 2]) / 3;
        }
        
        int motionPixelCount = 0;
        if (prevGrayPixels.isAllocated()) {
            unsigned char* prev = prevGrayPixels.getData();
            unsigned char* maskDst = motionMaskPixels.getData();
            for(int i = 0; i < 160 * 120; i++) {
                bool isMoving = abs((int)dst[i] - (int)prev[i]) > 25;
                if (isMoving) {
                    motionPixelCount++;
                }
                maskDst[i] = isMoving ? 255 : 0;
            }
            motionMaskTex.loadData(motionMaskPixels);
            
            if (showDebug.get()) {
                contourFinder.findContours(motionMaskPixels);
            }
        } else {
            unsigned char* maskDst = motionMaskPixels.getData();
            memset(maskDst, 0, 160 * 120);
            motionMaskTex.loadData(motionMaskPixels);
        }
        
        prevGrayPixels = currentGray;
        
        if (reactiveMode) {
            float normalizedMotion = ofMap(motionPixelCount, 0, 160 * 120 * motionThreshold.get(), 0.0, 1.0, true);
            smoothedAmount = ofLerp(smoothedAmount, normalizedMotion, 0.05f);
            glitchAmount.set(smoothedAmount);
        }
    } else {
        prevGrayPixels.clear();
    }

    float amount = glitchAmount.get();
    bool ultraLowActive = amount > ultraLowThreshold.get();
    bool lowActive = amount > lowThreshold.get();
    bool medActive = amount > medThreshold.get();
    bool highActive = amount > highThreshold.get();
    bool extremeActive = amount > extremeThreshold.get();

    bool newStates[14] = {
        ultraLowActive,
        ultraLowActive,
        lowActive,
        medActive,
        highActive,
        highActive,
        extremeActive,
        extremeActive,
        lowActive && lowRedRaise.get(),
        lowActive && lowGreenRaise.get(),
        lowActive && lowBlueRaise.get(),
        medActive && medRedInvert.get(),
        medActive && medGreenInvert.get(),
        medActive && medBlueInvert.get()
    };

    ofxPostGlitchType fxTypes[14] = {
        OFXPOSTGLITCH_OUTLINE,
        OFXPOSTGLITCH_GLOW,
        OFXPOSTGLITCH_NOISE,
        OFXPOSTGLITCH_CONVERGENCE,
        OFXPOSTGLITCH_CUTSLIDER,
        OFXPOSTGLITCH_SHAKER,
        OFXPOSTGLITCH_CR_HIGHCONTRAST,
        OFXPOSTGLITCH_TWIST,
        OFXPOSTGLITCH_CR_REDRAISE,
        OFXPOSTGLITCH_CR_GREENRAISE,
        OFXPOSTGLITCH_CR_BLUERAISE,
        OFXPOSTGLITCH_CR_REDINVERT,
        OFXPOSTGLITCH_CR_GREENINVERT,
        OFXPOSTGLITCH_CR_BLUEINVERT
    };

    for(int i=0; i<14; i++) {
        if(currentFxStates[i] != newStates[i]) {
            postGlitch->setFx(fxTypes[i], newStates[i]);
            currentFxStates[i] = newStates[i];
        }
    }

    postGlitch->setVal(0, slideSpeed.get());
    postGlitch->setVal(1, slicerTimewarp.get());
    postGlitch->setVal(2, contrastIntensity.get());
    postGlitch->generateFx();

    processedFbo.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255);
    if(enableV002) {
        v002Shader.begin();
        v002Shader.setUniformTexture("tex0", combinedInputFbo.getTexture(), 0);
        v002Shader.setUniformTexture("tex1", noiseTexture, 1);
        v002Shader.setUniform2f("texdim0", (float)combinedInputFbo.getWidth(), (float)combinedInputFbo.getHeight());
        v002Shader.setUniform1f("barsamount", v002Bars.get());
        v002Shader.setUniform1f("distortion", v002Distortion.get());
        v002Shader.setUniform1i("resolution", v002Resolution.get());
        v002Shader.setUniform1f("vsync", ofGetElapsedTimef() * v002Vsync.get());
        v002Shader.setUniform1f("hsync", ofGetElapsedTimef() * v002Hsync.get());
        
        combinedInputFbo.draw(0, 0);
        v002Shader.end();
    } else {
        combinedInputFbo.draw(0, 0);
    }
    processedFbo.end();

    maskedFbo.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255);
    if (enableMask.get() && motionMaskTex.isAllocated()) {
        maskShader.begin();
        maskShader.setUniformTexture("texClean", cleanInputFbo.getTexture(), 0);
        maskShader.setUniformTexture("texGlitched", processedFbo.getTexture(), 1);
        maskShader.setUniformTexture("texMask", motionMaskTex, 2);
        maskShader.setUniform2f("maskScale", 160.0f / combinedInputFbo.getWidth(), 120.0f / combinedInputFbo.getHeight());
        maskShader.setUniform1i("maskMotionOnly", maskMotionOnly.get() ? 1 : 0);
        
        cleanInputFbo.draw(0, 0);
        maskShader.end();
    } else {
        processedFbo.draw(0, 0);
    }
    maskedFbo.end();

    // Mesh-glitch needs texcoords in full-res pixel space (gridMesh was built
    // for the full canvas), so that combo alone keeps the full-res path.
    // Otherwise, skip the readback/JPEG round-trip entirely when FBO Glitch
    // is off (previously ran unconditionally every frame, then just
    // re-uploaded the same pixels unchanged when the toggle was off), and
    // process the JPEG glitch pass at half-res when it's the only toggle on.
    bool useMeshGlitch = enableFboGlitch.get() && enableMeshGlitch.get();

    if (enableFboGlitch.get()) {
        if (useMeshGlitch) {
            maskedFbo.readToPixels(fboPixels);
        } else {
            glitchProcFbo.begin();
            ofClear(0, 0, 0, 0);
            ofSetColor(255);
            maskedFbo.draw(0, 0, glitchProcFbo.getWidth(), glitchProcFbo.getHeight());
            glitchProcFbo.end();
            glitchProcFbo.readToPixels(fboPixels);
        }

        ofImageQualityType qual = OF_IMAGE_QUALITY_MEDIUM;
        int q = fboJpegQuality.get();
        if (q <= 20) qual = OF_IMAGE_QUALITY_WORST;
        else if (q <= 40) qual = OF_IMAGE_QUALITY_LOW;
        else if (q <= 60) qual = OF_IMAGE_QUALITY_MEDIUM;
        else if (q <= 80) qual = OF_IMAGE_QUALITY_HIGH;
        else qual = OF_IMAGE_QUALITY_BEST;

        ofSaveImage(fboPixels, fboJpegBuffer, OF_IMAGE_FORMAT_JPEG, qual);

        char* data = fboJpegBuffer.getData();
        size_t size = fboJpegBuffer.size();
        int offset = fboJpegOffset.get();
        if (offset < 600) offset = 600;

        // The fixed 600-byte floor above is a guess, not an actual measurement
        // of this JPEG's header size - quantization/Huffman table size varies
        // with resolution and quality, and can exceed 600 bytes. Corrupting a
        // byte inside those tables (rather than the entropy-coded scan data
        // after them) desyncs the whole decode, which is what was blowing the
        // frame out to solid white instead of the intended localized glitch
        // blocks. Scan for the real Start-Of-Scan marker (0xFF 0xDA) and never
        // corrupt anything before the scan data actually starts, regardless of
        // what the offset slider is set to.
        size_t safeOffset = (size_t)offset;
        for (size_t i = 2; i + 3 < size; i++) {
            if ((unsigned char)data[i] == 0xFF && (unsigned char)data[i + 1] == 0xDA) {
                int segLen = ((unsigned char)data[i + 2] << 8) | (unsigned char)data[i + 3];
                safeOffset = std::max(safeOffset, i + 2 + (size_t)segLen);
                break;
            }
        }

        if (safeOffset < size) {
            float prob = fboJpegCorruption.get();
            for (size_t i = safeOffset; i < size - 2; i++) {
                if (ofRandom(1.0f) < prob) {
                    data[i] = (char)ofRandom(0, 256);
                }
            }
        }

        ofLoadImage(fboJpegTexture, fboJpegBuffer);
        fboJpegTexture.setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    }

    finalFbo.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255);
    if (!enableFboGlitch.get()) {
        // No glitch pass active - pass the masked composite straight through
        // at full res, no readback/JPEG round-trip needed at all.
        maskedFbo.draw(0, 0, finalFbo.getWidth(), finalFbo.getHeight());
    } else if (useMeshGlitch) {
        displacedMesh = gridMesh;
        float time = ofGetElapsedTimef() * meshNoiseSpeed.get();
        float scale = meshNoiseScale.get();
        float displace = meshDisplace.get();

        auto& vertices = displacedMesh.getVertices();
        for (size_t i = 0; i < vertices.size(); i++) {
            float xVal = vertices[i].x;
            float yVal = vertices[i].y;

            float noiseX = ofSignedNoise(xVal * scale, yVal * scale, time);
            float noiseY = ofSignedNoise(xVal * scale + 100.0f, yVal * scale + 100.0f, time);
            float noiseZ = ofSignedNoise(xVal * scale + 200.0f, yVal * scale + 200.0f, time);

            vertices[i].x += noiseX * displace;
            vertices[i].y += noiseY * displace;
            vertices[i].z += noiseZ * displace;
        }

        if (fboJpegTexture.isAllocated()) {
            fboJpegTexture.bind();
            displacedMesh.draw();
            fboJpegTexture.unbind();
        }
    } else if (fboJpegTexture.isAllocated()) {
        // fboJpegTexture is half-res here (no mesh involved) - plain scaled
        // draw upscales it back to the full canvas.
        fboJpegTexture.draw(0, 0, finalFbo.getWidth(), finalFbo.getHeight());
    }
    finalFbo.end();

    slitscanBuffer[slitscanBufferIndex].begin();
    finalFbo.draw(0, 0, combinedInputFbo.getWidth() / 2, combinedInputFbo.getHeight() / 2);
    slitscanBuffer[slitscanBufferIndex].end();
    
    slitscanBufferIndex = (slitscanBufferIndex + 1) % maxSlitscanHistory;
}

void GlitchLibraryPlugin::draw(ofFbo& renderTarget, InputManager& inputManager) {
    if (!active) return;

    renderTarget.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255, 255 * opacity);
    
    float targetW = renderTarget.getWidth();
    float targetH = renderTarget.getHeight();
    float sourceW = combinedInputFbo.getWidth();
    float sourceH = combinedInputFbo.getHeight();

    if (enableTemporalSlitscan) {
        int h = sliceHeight.get();
        if (h < 1) h = 1;
        
        float scaleY = targetH / sourceH;
        
        for (int y = 0; y < sourceH; y += h) {
            int frameOffset = (y / h) * slitscanDelay.get();
            int targetIdx = (slitscanBufferIndex - 1 - frameOffset + maxSlitscanHistory) % maxSlitscanHistory;
            if (targetIdx < 0) targetIdx = 0;
            
            float targetY = y * scaleY;
            float targetSliceH = h * scaleY;
            
            slitscanBuffer[targetIdx].getTexture().drawSubsection(0, targetY, targetW, targetSliceH, 0, y / 2.0f, sourceW / 2.0f, h / 2.0f);
        }
    } else {
        finalFbo.draw(0, 0, targetW, targetH);
    }
    
    if(showDebug) {
        ofPushMatrix();
        ofScale(targetW / 160.0f, targetH / 120.0f);
        contourFinder.draw();
        ofPopMatrix();
    }
    renderTarget.end();
}

ofParameterGroup& GlitchLibraryPlugin::getParameters() {
    return allParameters;
}

void GlitchLibraryPlugin::drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
    ofPushStyle();
    ofSetColor(255);
    if (enableTemporalSlitscan) {
        // Draw a simplified version of slitscan for preview or just the final output
        finalFbo.draw(x, y, w, h);
    } else {
        finalFbo.draw(x, y, w, h);
    }
    
    if (!active) {
        ofFill();
        ofSetColor(0, 0, 0, 150);
        ofDrawRectangle(x, y, w, h);
        ofSetColor(255);
        ofDrawBitmapString("INACTIVE", x + w/2 - 35, y + h/2);
    }
    ofPopStyle();
}

void GlitchLibraryPlugin::onFilePathChanged(string& path) {
    if (path != "") {
        localVidPlayer->loadAsync(path);
        localVidPlayer->setVolume(0);
        localVidPlayer->setLoopState(OF_LOOP_NORMAL);
        inputSource = 1; // Switch to File input so the loaded video is actually shown
    }
}

void GlitchLibraryPlugin::onFilePathTriggered() {
    string path = MacHelper::openFileDialog("Select Video for Glitch Library", {"mov", "mp4", "m4v", "avi"});
    if (path != "") {
        filePath = path;
    }
}

bool GlitchLibraryPlugin::loadVideo(string path) {
    filePath = path;
    inputSource = 1; // Switch to File input
    return true;
}
