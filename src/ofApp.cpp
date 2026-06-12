#include "ofApp.h"

void ofApp::setup() {
    if (bInitialized) return;
    
    ofSetWindowTitle("LOOP // Unified Visual Engine");
    ofSetFrameRate(60);
    ofSetVerticalSync(true);

    masterFbo.allocate(1920, 1080, GL_RGBA);
    pluginIntermediateFbo.allocate(1920, 1080, GL_RGBA);
    
    masterServer.setName("LOOP Master Output");

    inputManager.setup();

    // Initialize Plugins
    plugins.push_back(std::make_shared<GlitchLibraryPlugin>());
    plugins.push_back(std::make_shared<LiveDatamoshPlugin>());
    plugins.push_back(std::make_shared<AlchemyPlugin>());
    plugins.push_back(std::make_shared<RuttEtraPlugin>());
    plugins.push_back(std::make_shared<TextGeneratorPlugin>());

    for (auto& p : plugins) {
        p->setup(1920, 1080);
    }

    systemManager.setup();
    systemManager.globalClear.addListener(this, &ofApp::onGlobalClear);
    
    selectedPluginIndex = -1;
    bInitialized = true;
}

void ofApp::update() {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) return;

    if (systemManager.globalStop) {
        for (auto& p : plugins) p->active = false;
        systemManager.globalStop = false;
    }

    inputManager.update();

    // 1. Update Plugins
    for (auto& p : plugins) {
        if (p->active) {
            p->update(inputManager);
        }
    }

    // 2. Composite Master FBO
    masterFbo.begin();
    ofClear(0, 0, 0, 0);
    ofEnableAlphaBlending();
    for (auto& p : plugins) {
        if (p->active && p->opacity > 0.0f) {
            p->draw(pluginIntermediateFbo, inputManager);
            
            // Apply individual blend mode
            if (p->blendMode == 1) ofEnableBlendMode(OF_BLENDMODE_ADD);
            else if (p->blendMode == 2) ofEnableBlendMode(OF_BLENDMODE_SCREEN);
            else if (p->blendMode == 3) ofEnableBlendMode(OF_BLENDMODE_MULTIPLY);
            else ofEnableAlphaBlending(); // 0 is Alpha

            ofSetColor(255, 255, 255, p->opacity * 255.0f);
            pluginIntermediateFbo.draw(0, 0);
        }
    }
    ofDisableAlphaBlending();
    masterFbo.end();

    masterServer.publishTexture(&masterFbo.getTexture());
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
    ofDrawBitmapString("LOOP // UNIFIED VISUAL ENGINE", 20, 32);
    ofPopStyle();

    // Master Preview
    float previewX = 1080.0f;
    float previewY = 590.0f;
    float previewW = 500.0f;
    float previewH = 281.0f;
    ofPushStyle();
    ofSetColor(0);
    ofDrawRectangle(previewX, previewY, previewW, previewH);
    ofSetColor(255);
    masterFbo.draw(previewX, previewY, previewW, previewH);
    ofNoFill();
    ofSetColor(255, 0, 128, 200);
    ofDrawRectangle(previewX, previewY, previewW, previewH);
    ofPopStyle();

    systemManager.drawGui();
    if (selectedPluginIndex != -1) {
        pluginGui.draw();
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
}

void ofApp::onGlobalClear() {
    masterFbo.begin(); ofClear(0, 0, 0, 0); masterFbo.end();
    pluginIntermediateFbo.begin(); ofClear(0, 0, 0, 0); pluginIntermediateFbo.end();
}

void ofApp::keyPressed(int key) {
    if (key == ' ') systemManager.globalStop = true;
    
    for (auto& p : plugins) {
        if (p->name == "TextGenerator" || p->active) {
            p->keyPressed(key);
        }
    }
}

void ofApp::keyReleased(int key) {
    for (auto& p : plugins) if (p->active) p->keyReleased(key);
}

void ofApp::mouseMoved(int x, int y) {}

void ofApp::mouseDragged(int x, int y, int button) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        for (auto& p : plugins) if (p->name == "Alchemy") p->mouseDragged(x, y, button);
    } else {
        for (auto& p : plugins) if (p->active) p->mouseDragged(x, y, button);
    }
}

void ofApp::mousePressed(int x, int y, int button) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        for (auto& p : plugins) if (p->name == "Alchemy") p->mousePressed(x, y, button);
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
    for (auto& p : plugins) if (p->active) p->mouseReleased(x, y, button);
}

void ofApp::mouseEntered(int x, int y) {}

void ofApp::mouseExited(int x, int y) {}

void ofApp::windowResized(int w, int h) {}

void ofApp::gotMessage(ofMessage msg) {}

void ofApp::dragEvent(ofDragInfo dragInfo) {}

void ofApp::updatePluginGui() {
    if (selectedPluginIndex >= 0) {
        pluginGui.clear();
        pluginGui.setup(plugins[selectedPluginIndex]->name, "settings_" + plugins[selectedPluginIndex]->name + ".xml", 20, 80);
        pluginGui.add(plugins[selectedPluginIndex]->getParameters());
    }
}
