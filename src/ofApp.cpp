#include "ofApp.h"
#include "SourceNodes.h"
#include "GlslEditorNode.h"
#include "FeedbackNode.h"
#include "BrutalistFXNode.h"
#include "PluginNodes.h"
#include "ModulatorNodes.h"
#include "AiNodes.h"

void ofApp::setup() {
    if (bInitialized) return;
    
    ofSetWindowTitle("LOOP // Unified Visual Engine");
    ofSetFrameRate(60);
    ofSetVerticalSync(true);

    masterFbo.allocate(1920, 1080, GL_RGBA);
    masterFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    pluginIntermediateFbo.allocate(1920, 1080, GL_RGBA);
    pluginIntermediateFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
    chainFbo.allocate(1920, 1080, GL_RGBA);
    chainFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);

    masterServer.setName("LOOP Master Output");

    inputManager.setup();

    // Initialize Plugins
    plugins.push_back(std::make_shared<GlitchLibraryPlugin>());
    plugins.push_back(std::make_shared<LiveDatamoshPlugin>());
    plugins.push_back(std::make_shared<AlchemyV2Plugin>());
    plugins.push_back(std::make_shared<RuttEtraPlugin>());
    plugins.push_back(std::make_shared<TextGeneratorPlugin>());

    for (auto& p : plugins) {
        p->setup(1920, 1080);
    }

    systemManager.setup();
    systemManager.globalClear.addListener(this, &ofApp::onGlobalClear);
    helpOverlay.setup();

    selectedPluginIndex = -1;
    setupNodeGraph();
    bInitialized = true;
}

void ofApp::setupNodeGraph() {
    nodeGraph.setup(1920, 1080);
    
    // Add Nodes
    auto cam = std::make_shared<CameraNode>(&inputManager);
    auto video = std::make_shared<VideoNode>(&inputManager);
    auto syphon = std::make_shared<SyphonNode>(&inputManager);
    auto glsl = std::make_shared<GlslEditorNode>();
    auto feedback = std::make_shared<FeedbackNode>();
    auto fx = std::make_shared<BrutalistFXNode>();
    auto output = std::make_shared<OutputNode>();
    
    nodeGraph.addNode(cam);
    nodeGraph.addNode(video);
    nodeGraph.addNode(syphon);
    nodeGraph.addNode(glsl);
    nodeGraph.addNode(feedback);
    nodeGraph.addNode(fx);
    nodeGraph.addNode(output);
    
    auto alchemy = std::make_shared<AlchemyNode>(&inputManager);
    auto text = std::make_shared<TextNode>(&inputManager);
    auto glitch = std::make_shared<GlitchNode>(&inputManager);
    auto datamosh = std::make_shared<DatamoshNode>(&inputManager);
    auto rutt = std::make_shared<RuttEtraNode>(&inputManager);
    auto mix = std::make_shared<MixNode>();
    auto syphonOut = std::make_shared<SyphonOutNode>();
    auto oscillator = std::make_shared<OscillatorNode>();
    auto aiGlsl = std::make_shared<AiGlslNode>();

    nodeGraph.addNode(alchemy);
    nodeGraph.addNode(text);
    nodeGraph.addNode(glitch);
    nodeGraph.addNode(datamosh);
    nodeGraph.addNode(rutt);
    nodeGraph.addNode(mix);
    nodeGraph.addNode(syphonOut);
    nodeGraph.addNode(oscillator);
    nodeGraph.addNode(aiGlsl);
    
    // Default patching connection: cam -> glsl -> feedback -> fx -> output
    nodeGraph.connect("cam", "out", "glsl", "in");
    nodeGraph.connect("glsl", "out", "feedback", "in");
    nodeGraph.connect("feedback", "out", "fx", "in");
    nodeGraph.connect("fx", "out", "output", "in");
    
    // Setup overlays
    liveConsole.setup(&nodeGraph);
    nodeGui.setup(&nodeGraph);
    
    // Initialize AI API capabilities
    AiManager::getInstance().setup();
    
    // Default mode -> NodeGraph
    engineMode = 1;
    
    // Link double click event
    nodeGui.onNodeDoubleClicked = [this](std::shared_ptr<Node> node) {
        if (node->id == "glsl") {
            liveConsole.active = true;
        }
    };
}

void ofApp::update() {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) return;

    if (systemManager.globalStop) {
        for (auto& p : plugins) p->active = false;
        systemManager.globalStop = false;
    }

    inputManager.update();
    AiManager::getInstance().update();

    if (engineMode == 0) {
        masterFbo.begin();
        ofClear(0, 0, 0, 0);
        masterFbo.end();

        // Update + composite each active plugin in one interleaved pass (stack
        // order = the </> reorder order) so a plugin whose Input Source is set
        // to "Chain" can be fed the master composite as accumulated so far,
        // i.e. everything already stacked/chained below it. Plugins left on
        // Cam/File/Syphon are unaffected - they keep reading the shared raw
        // feed and layering independently, same as before.
        for (auto& p : plugins) {
            if (!p->active) continue;

            // Snapshot masterFbo's current content - can't sample it directly
            // while it's the bound render target for the blend step below.
            chainFbo.begin();
            ofClear(0, 0, 0, 0);
            ofSetColor(255);
            masterFbo.draw(0, 0);
            chainFbo.end();

            // Kept active across both update() and draw() below - some
            // plugins (e.g. RuttEtraPlugin) only pick their input texture
            // inside draw(), not update().
            bool feedChain = p->needsChainInput();
            if (feedChain) inputManager.setOverrideTexture(&chainFbo.getTexture());

            p->update(inputManager);

            if (p->opacity > 0.0f) {
                p->draw(pluginIntermediateFbo, inputManager);

                masterFbo.begin();
                // Apply individual blend mode
                if (p->blendMode == 1) ofEnableBlendMode(OF_BLENDMODE_ADD);
                else if (p->blendMode == 2) ofEnableBlendMode(OF_BLENDMODE_SCREEN);
                else if (p->blendMode == 3) ofEnableBlendMode(OF_BLENDMODE_MULTIPLY);
                else ofEnableAlphaBlending(); // 0 is Alpha

                ofSetColor(255, 255, 255, p->opacity * 255.0f);
                pluginIntermediateFbo.draw(0, 0);
                ofDisableAlphaBlending();
                masterFbo.end();
            }

            if (feedChain) inputManager.clearOverrideTexture();
        }

        masterServer.publishTexture(&masterFbo.getTexture());
    } else {
        // 1. Update Node Graph
        nodeGraph.update();
        
        // 2. Update Overlays
        nodeGui.update();
        liveConsole.update();

        // 3. Composite output into masterFbo
        auto outNode = std::dynamic_pointer_cast<OutputNode>(nodeGraph.getNode("output"));
        masterFbo.begin();
        ofClear(0, 0, 0, 255);
        if (outNode) {
            ofSetColor(255);
            outNode->internalFbo.draw(0, 0);
        }
        masterFbo.end();

        masterServer.publishTexture(&masterFbo.getTexture());
    }
}

void ofApp::draw() {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        ofBackground(20, 20, 25);
        // Find alchemy plugin and let it draw its canvas
        for (auto& p : plugins) {
            if (p->name == "Alchemy") {
                p->drawPreview(0, 0, ofGetWidth(), ofGetHeight(), inputManager);
            }
        }
        return;
    }

    ofBackground(12, 12, 16);

    // Draw technical grid
    ofPushStyle();
    ofSetColor(20, 20, 28, 120);
    for (int x = 0; x < ofGetWidth(); x += 40) ofDrawLine(x, 0, x, ofGetHeight());
    for (int y = 0; y < ofGetHeight(); y += 40) ofDrawLine(0, y, ofGetWidth(), y);
    ofPopStyle();

    // Header
    ofPushStyle();
    ofFill();
    ofSetColor(18, 18, 24);
    ofDrawRectangle(0, 0, ofGetWidth(), 55);
    ofSetColor(255, 0, 128);
    ofDrawRectangle(0, 53, ofGetWidth(), 2);
    ofSetColor(255);
    if (engineMode == 0) {
        ofDrawBitmapString("LOOP // UNIFIED VISUAL ENGINE (Press \\ to toggle mode)", 20, 32);
    } else {
        ofDrawBitmapString("LOOP // MODULAR NODE ENGINE (\\: mode | TAB: toggle GUI | `: Console)", 20, 32);
    }
    ofPopStyle();

    // Master Preview
    if (engineMode == 1 && !draggingPreview && !resizingPreview) {
        // Just for initialization if it hasn't been moved yet. Actually, let's keep it persistent across modes.
    }
    
    ofPushStyle();
    ofSetColor(0);
    ofDrawRectangle(previewRect);
    ofSetColor(255);
    masterFbo.draw(previewRect);
    ofNoFill();
    ofSetColor(255, 0, 128, 200);
    ofDrawRectangle(previewRect);
    
    // Draw resize handle
    if (!previewFullscreen) {
        ofFill();
        ofDrawRectangle(previewRect.x + previewRect.width - 15, previewRect.y + previewRect.height - 15, 15, 15);
    }
    ofPopStyle();

    if (engineMode == 0) {
        systemManager.drawGui();
        if (selectedPluginIndex != -1) {
            drawPluginGui();
        }

        inputManager.drawGui();

        // Bottom Plugin List (Dashboard)
        float listX = 20.0f;
        float listY = 625.0f;
        float listW = 1020.0f;
        float listH = 250.0f;
        ofPushStyle();
        ofFill();
        ofSetColor(15, 15, 22, 220);
        ofDrawRectRounded(listX, listY, listW, listH, 6);
        
        for (int i = 0; i < plugins.size(); i++) {
            float px = listX + 15.0f + i * 200.0f;
            float py = listY + 45.0f;
            float pw = 190.0f;
            float ph = 107.0f;
            
            if (plugins[i]->active || i == selectedPluginIndex) {
                plugins[i]->drawPreview(px, py, pw, ph, inputManager);
            } else {
                ofPushStyle();
                ofFill();
                ofSetColor(30, 30, 40);
                ofDrawRectangle(px, py, pw, ph);
                ofSetColor(100);
                ofDrawBitmapString(plugins[i]->name, px + 10, py + 20);
                ofPopStyle();
            }
            
            // Pipeline Controls (Move Left / Right)
            ofPushStyle();
            ofFill();
            ofSetColor(40, 40, 50, 200);
            if (i > 0) {
                ofDrawRectangle(px, py - 30, 40, 25);
                ofSetColor(255);
                ofDrawBitmapString("<", px + 15, py - 13);
                ofSetColor(40, 40, 50, 200);
            }
            if (i < (int)plugins.size() - 1) {
                ofDrawRectangle(px + pw - 40, py - 30, 40, 25);
                ofSetColor(255);
                ofDrawBitmapString(">", px + pw - 25, py - 13);
            }
            ofPopStyle();

            if (i == selectedPluginIndex) {
                ofNoFill();
                ofSetLineWidth(3);
                ofSetColor(0, 255, 255);
                ofDrawRectangle(px, py, pw, ph);
            }
        }
        ofPopStyle();
    } else {
        // Draw Node GUI Canvas
        nodeGui.draw();
        
        // Draw Live Code Console Overlay
        liveConsole.draw();
    }

    // Floating shortcuts reference (F1) - always on top, in either mode.
    helpOverlay.draw();
}

void ofApp::onGlobalClear() {
    masterFbo.begin(); ofClear(0, 0, 0, 0); masterFbo.end();
    pluginIntermediateFbo.begin(); ofClear(0, 0, 0, 0); pluginIntermediateFbo.end();
}

void ofApp::keyPressed(int key) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        drawingWindow->makeCurrent();
    }

    // Global Hotkeys (Intercepted before typing)
    if (key == OF_KEY_F1) {
        helpOverlay.active = !helpOverlay.active;
        return;
    }

    if (key == '`' || key == '~') {
        liveConsole.active = !liveConsole.active;
        return;
    }

    if (key == '\\') {
        engineMode = (engineMode == 0) ? 1 : 0;
        return;
    }

    if (engineMode == 1) {
        if (key == OF_KEY_TAB) {
            nodeGui.active = !nodeGui.active;
            return;
        }
        if (liveConsole.active) {
            liveConsole.keyPressed(key);
        }
        // Node Graph mode has no use for legacy plugin key handling
        // (space-bar stop, TextGenerator typing, etc.) - don't fall through.
        return;
    }

    if (key == OF_KEY_TAB) {
        inputManager.active = !inputManager.active;
        return;
    }

    if (key == ' ') systemManager.globalStop = true;

    for (auto& p : plugins) {
        if (p->name == "TextGenerator" || p->active) {
            p->keyPressed(key);
        }
    }
}

void ofApp::keyReleased(int key) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        drawingWindow->makeCurrent();
    }
    if (engineMode == 0) {
        for (auto& p : plugins) if (p->active) p->keyReleased(key);
    }
}

void ofApp::mouseMoved(int x, int y) {
    // Hover events feed the vector Alchemy engine's hover-driven affects
    // (Random, Smooth, Repeat) and Inverse Shapes' mouse-up drawing.
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        drawingWindow->makeCurrent();
        for (auto& p : plugins) if (p->name == "Alchemy") p->mouseMoved(x, y);
        return;
    }
    if (engineMode == 0) {
        for (auto& p : plugins) if (p->active) p->mouseMoved(x, y);
    }
}

void ofApp::mouseDragged(int x, int y, int button) {
    if (draggingPluginGuiScrollbar) {
        float contentHeight = pluginGui.getHeight();
        ofRectangle track = getPluginGuiScrollbarTrack();
        ofRectangle thumb = getPluginGuiScrollbarThumb(track, contentHeight);
        float maxScroll = std::max(0.0f, contentHeight - kPluginGuiViewportHeight);
        float travel = std::max(1.0f, track.height - thumb.height);
        float thumbY = ofClamp(y - pluginGuiScrollbarGrabDy, track.y, track.y + travel);
        pluginGuiScroll = maxScroll * ((thumbY - track.y) / travel);
        return;
    }

    if (resizingPreview) {
        // Drag freely, but keep the box locked to the final output's aspect ratio.
        float aspect = masterFbo.getWidth() / masterFbo.getHeight();
        float newW = std::max(100.0f, x - previewRect.x);
        float newH = newW / aspect;
        if (newH < 56.0f) {
            newH = 56.0f;
            newW = newH * aspect;
        }
        previewRect.width = newW;
        previewRect.height = newH;
        return;
    }
    if (draggingPreview) {
        previewRect.x = x - dragOffset.x;
        previewRect.y = y - dragOffset.y;
        return;
    }

    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        drawingWindow->makeCurrent();
        for (auto& p : plugins) if (p->name == "Alchemy") p->mouseDragged(x, y, button);
    } else {
        if (engineMode == 1) {
            if (liveConsole.active) return;
            nodeGui.mouseDragged(x, y, button);
        } else {
            for (auto& p : plugins) if (p->active) p->mouseDragged(x, y, button);
        }
    }
}

void ofApp::mousePressed(int x, int y, int button) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        drawingWindow->makeCurrent();
        for (auto& p : plugins) if (p->name == "Alchemy") p->mousePressed(x, y, button);
        return;
    }

    // Check Master Preview resize / drag
    ofRectangle resizeHandle(previewRect.x + previewRect.width - 15, previewRect.y + previewRect.height - 15, 15, 15);
    if (!previewFullscreen && resizeHandle.inside(x, y)) {
        resizingPreview = true;
        return;
    } else if (previewRect.inside(x, y)) {
        uint64_t now = ofGetElapsedTimeMillis();
        if (now - lastPreviewClickTime < 300) {
            // Double click toggle fullscreen
            previewFullscreen = !previewFullscreen;
            if (previewFullscreen) {
                previousPreviewRect = previewRect;
                previewRect.set(0, 0, ofGetWidth(), ofGetHeight());
            } else {
                previewRect = previousPreviewRect;
            }
            draggingPreview = false;
        } else {
            if (!previewFullscreen) {
                draggingPreview = true;
                dragOffset = ofVec2f(x - previewRect.x, y - previewRect.y);
            }
        }
        lastPreviewClickTime = now;
        return;
    }

    if (engineMode == 0 && selectedPluginIndex != -1) {
        float contentHeight = pluginGui.getHeight();
        if (contentHeight > kPluginGuiViewportHeight) {
            ofRectangle thumb = getPluginGuiScrollbarThumb(getPluginGuiScrollbarTrack(), contentHeight);
            if (thumb.inside(x, y)) {
                draggingPluginGuiScrollbar = true;
                pluginGuiScrollbarGrabDy = y - thumb.y;
                return;
            }
        }
    }

    if (engineMode == 1) {
        if (liveConsole.active) return;
        nodeGui.mousePressed(x, y, button);
        return;
    }

    // Selection logic for bottom cards
    float listX = 20.0f;
    float listY = 625.0f;
    bool clickedUI = false;
    for (int i = 0; i < (int)plugins.size(); i++) {
        float px = listX + 15.0f + i * 200.0f;
        float py = listY + 45.0f;
        float pw = 190.0f;
        float ph = 107.0f;

        // Move Left Click
        if (i > 0 && x >= px && x <= px + 40 && y >= py - 30 && y <= py - 5) {
            std::swap(plugins[i], plugins[i-1]);
            if (selectedPluginIndex == i) selectedPluginIndex = i - 1;
            else if (selectedPluginIndex == i - 1) selectedPluginIndex = i;
            updatePluginGui();
            return;
        }
        // Move Right Click
        if (i < (int)plugins.size() - 1 && x >= px + pw - 40 && x <= px + pw && y >= py - 30 && y <= py - 5) {
            std::swap(plugins[i], plugins[i+1]);
            if (selectedPluginIndex == i) selectedPluginIndex = i + 1;
            else if (selectedPluginIndex == i + 1) selectedPluginIndex = i;
            updatePluginGui();
            return;
        }

        if (x >= px && x <= px + pw && y >= py && y <= py + ph) {
            selectedPluginIndex = i;
            updatePluginGui();
            clickedUI = true;
            break;
        }
    }
    
    if (!clickedUI) {
        for (auto& p : plugins) if (p->active) p->mousePressed(x, y, button);
    }
}

void ofApp::mouseReleased(int x, int y, int button) {
    if (draggingPluginGuiScrollbar) {
        draggingPluginGuiScrollbar = false;
        return;
    }

    if (draggingPreview || resizingPreview) {
        draggingPreview = false;
        resizingPreview = false;
        return;
    }

    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        drawingWindow->makeCurrent();
        // Matches mousePressed/mouseDragged: dispatch straight to Alchemy
        // regardless of its "Active" toggle, since that's the only plugin
        // this window ever draws into. Without this early return it fell
        // through to the generic `if (p->active)`-gated loop below, so a
        // ribbon strand being dragged with Alchemy inactive would never see
        // its mouseReleased and stay pinned to the cursor forever (bar the
        // brush's own auto-release timeout).
        for (auto& p : plugins) if (p->name == "Alchemy") p->mouseReleased(x, y, button);
        return;
    }
    if (engineMode == 1) {
        if (liveConsole.active) return;
        nodeGui.mouseReleased(x, y, button);
    } else {
        for (auto& p : plugins) if (p->active) p->mouseReleased(x, y, button);
    }
}

void ofApp::mouseEntered(int x, int y) {}

void ofApp::mouseExited(int x, int y) {}

void ofApp::mouseScrolled(int x, int y, float scrollX, float scrollY) {
    if (engineMode == 1) {
        // Node mode: scroll the settings sidebar's parameter list
        nodeGui.mouseScrolled(x, y, scrollY);
        return;
    }
    if (engineMode != 0 || selectedPluginIndex == -1) return;
    float contentHeight = pluginGui.getHeight();
    if (contentHeight <= kPluginGuiViewportHeight) return;

    ofRectangle viewport(20.0f, 80.0f, pluginGui.getWidth(), kPluginGuiViewportHeight);
    if (!viewport.inside(x, y)) return;

    float maxScroll = contentHeight - kPluginGuiViewportHeight;
    pluginGuiScroll = ofClamp(pluginGuiScroll - scrollY * 20.0f, 0.0f, maxScroll);
}

void ofApp::windowResized(int w, int h) {}

void ofApp::gotMessage(ofMessage msg) {}

void ofApp::dragEvent(ofDragInfo dragInfo) {}

void ofApp::updatePluginGui() {
    if (selectedPluginIndex >= 0) {
        pluginGui.clear();
        pluginGui.setup(plugins[selectedPluginIndex]->name, "settings_" + plugins[selectedPluginIndex]->name + ".xml", 20, 80);
        pluginGui.add(plugins[selectedPluginIndex]->getParameters());
        pluginGuiScroll = 0.0f;
    }
}

// Track sits just right of the panel, spanning the clipped viewport height.
ofRectangle ofApp::getPluginGuiScrollbarTrack() const {
    return ofRectangle(20.0f + pluginGui.getWidth() + 4.0f, 80.0f, kPluginGuiScrollbarWidth, kPluginGuiViewportHeight);
}

ofRectangle ofApp::getPluginGuiScrollbarThumb(const ofRectangle& track, float contentHeight) const {
    float visibleRatio = ofClamp(track.height / contentHeight, 0.0f, 1.0f);
    float thumbHeight = std::max(20.0f, track.height * visibleRatio);
    float maxScroll = std::max(0.0f, contentHeight - track.height);
    float thumbY = track.y;
    if (maxScroll > 0.0f) {
        thumbY += (pluginGuiScroll / maxScroll) * (track.height - thumbHeight);
    }
    return ofRectangle(track.x, thumbY, track.width, thumbHeight);
}

// Long plugin panels (e.g. GlitchLibrary's 40+ params) would otherwise spill
// past the bottom of the window or under the master preview / plugin dock.
// Clip drawing to a fixed-height viewport and offer a basic scrollbar instead.
void ofApp::drawPluginGui() {
    float contentHeight = pluginGui.getHeight();
    float maxScroll = std::max(0.0f, contentHeight - kPluginGuiViewportHeight);
    pluginGuiScroll = ofClamp(pluginGuiScroll, 0.0f, maxScroll);

    pluginGui.setPosition(20.0f, 80.0f - pluginGuiScroll);

    bool needsClip = contentHeight > kPluginGuiViewportHeight;
    if (needsClip) {
        ofRectangle nativeViewport = ofGetCurrentViewport();
        float scaleX = nativeViewport.width / ofGetWidth();
        float scaleY = nativeViewport.height / ofGetHeight();

        float clipX = nativeViewport.x + 20.0f * scaleX;
        float clipY = nativeViewport.y + (ofGetHeight() - (80.0f + kPluginGuiViewportHeight)) * scaleY;
        float clipW = pluginGui.getWidth() * scaleX;
        float clipH = kPluginGuiViewportHeight * scaleY;

        glEnable(GL_SCISSOR_TEST);
        glScissor((GLint)clipX, (GLint)clipY, (GLsizei)std::max(0.0f, clipW), (GLsizei)std::max(0.0f, clipH));
    }

    pluginGui.draw();

    if (needsClip) {
        glDisable(GL_SCISSOR_TEST);

        ofRectangle track = getPluginGuiScrollbarTrack();
        ofRectangle thumb = getPluginGuiScrollbarThumb(track, contentHeight);
        ofPushStyle();
        ofFill();
        ofSetColor(255, 255, 255, 40);
        ofDrawRectangle(track);
        ofSetColor(255, 0, 128, 220);
        ofDrawRectangle(thumb);
        ofPopStyle();
    }
}
