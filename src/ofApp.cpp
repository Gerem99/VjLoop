#include "ofApp.h"
#include "SourceNodes.h"
#include "GlslEditorNode.h"
#include "PluginNodes.h"
#include "ModulatorNodes.h"
#include "AiNodes.h"
#include "FolderScannerNode.h"
#include "DigitalGlitchNode.h"
#include "AnalogGlitchNode.h"
#include "MotionAnalyzerNode.h"
#include "ofAppGLFWWindow.h"
#include <GLFW/glfw3.h>

// Forward declaration if needed, but not strictly necessary here.

void ofApp::setup() {
    if (bInitialized) return;
    
    if (!ofFile::doesFileExist(ofToDataPath("Shaders/convergence.frag"))) {
        std::vector<std::string> searchPaths = {
            ofFilePath::getAbsolutePath("data/"),
            ofFilePath::getAbsolutePath("../data/"),
            ofFilePath::join(ofFilePath::getCurrentExeDir(), "../../../../data/"),
            ofFilePath::join(ofFilePath::getCurrentExeDir(), "../../../data/"),
            ofFilePath::join(ofFilePath::getCurrentExeDir(), "../Resources/data/"),
            ofFilePath::join(ofFilePath::getCurrentExeDir(), "data/")
        };
        for (const auto& path : searchPaths) {
            if (ofFile::doesFileExist(ofFilePath::join(path, "Shaders/convergence.frag"))) {
                ofSetDataPathRoot(ofFilePath::addTrailingSlash(path));
                break;
            }
        }
    }
    
    ofSetWindowTitle("LOOP // Unified Visual Engine");
    ofSetEscapeQuitsApp(false);
    ofSetFrameRate(60);
    ofSetVerticalSync(true);

    masterFbo.allocate(1920, 1080, GL_RGBA);
    masterFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);

    masterServer.setName("LOOP Master Output");

    inputManager.setup();
    systemManager.setup();
    systemManager.globalClear.addListener(this, &ofApp::onGlobalClear);
    helpOverlay.setup();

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
    auto output = std::make_shared<OutputNode>();
    
    nodeGraph.addNode(cam);
    nodeGraph.addNode(video);
    nodeGraph.addNode(syphon);
    nodeGraph.addNode(glsl);
    nodeGraph.addNode(output);
    
    auto alchemy = std::make_shared<AlchemyNode>(&inputManager);
    auto text = std::make_shared<TextNode>(&inputManager);
    auto digitalGlitch = std::make_shared<DigitalGlitchNode>();
    auto analogGlitch = std::make_shared<AnalogGlitchNode>();
    auto motionAnalyzer = std::make_shared<MotionAnalyzerNode>();
    motionAnalyzer->pos.set(400, 100); // Give it a visible spawn location above preview
    auto datamosh = std::make_shared<DatamoshNode>(&inputManager);
    auto rutt = std::make_shared<RuttEtraNode>(&inputManager);
    auto mix = std::make_shared<MixNode>();
    auto syphonOut = std::make_shared<SyphonOutNode>();
    auto oscillator = std::make_shared<OscillatorNode>();
    auto aiGlsl = std::make_shared<AiGlslNode>();
    auto folderScanner = std::make_shared<FolderScannerNode>();

    nodeGraph.addNode(alchemy);
    nodeGraph.addNode(text);
    nodeGraph.addNode(digitalGlitch);
    nodeGraph.addNode(analogGlitch);
    nodeGraph.addNode(motionAnalyzer);
    nodeGraph.addNode(datamosh);
    nodeGraph.addNode(rutt);
    nodeGraph.addNode(mix);
    nodeGraph.addNode(syphonOut);
    nodeGraph.addNode(oscillator);
    nodeGraph.addNode(aiGlsl);
    nodeGraph.addNode(folderScanner);
    
    // Default patching connection: cam -> glsl -> output
    nodeGraph.connect("cam", "out", "glsl", "in");
    nodeGraph.connect("glsl", "out", "output", "in");
    
    // Setup overlays
    liveConsole.setup(&nodeGraph);
    nodeGui.setup(&nodeGraph);
    
    // Initialize AI API capabilities
    AiManager::getInstance().setup();
    
    // Link double click event
    nodeGui.onNodeDoubleClicked = [this](std::shared_ptr<Node> node) {
        if (node->id == "glsl" || node->id == "ai_glsl") {
            liveConsole.active = true;
        } else if (node->typeName == "FolderScannerNode") {
            std::string path = MacHelper::openFileDialog("Select Folder", {});
            if (path != "") {
                auto folderNode = std::dynamic_pointer_cast<FolderScannerNode>(node);
                if (folderNode) folderNode->loadFolder(path);
            }
        } else if (node->typeName == "VideoNode") {
            std::string path = MacHelper::openFileDialog("Select Video", {"mp4", "mov", "avi", "mkv"});
            if (path != "") {
                inputManager.loadVideo(path);
            }
        }
    };
    
    // Auto-load last saved state
    if (ofFile("graph_save.json").exists()) {
        nodeGraph.loadFromJSON("graph_save.json");
    }
}

void ofApp::update() {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) return;

    if (systemManager.globalStop) {
        systemManager.globalStop = false;
    }

    inputManager.update();
    AiManager::getInstance().update();

    // 1. Update Node Graph
    nodeGraph.update();
    
    // Dynamic Window Hide/Show for Alchemy Node
    if (drawingWindow) {
        auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
        if (alchemyNode) {
            auto glfwWin = std::dynamic_pointer_cast<ofAppGLFWWindow>(drawingWindow);
            if (glfwWin && glfwWin->getGLFWWindow()) {
                static bool wasActive = true;
                bool isActive = alchemyNode->active;
                if (isActive != wasActive) {
                    if (isActive) {
                        glfwShowWindow(glfwWin->getGLFWWindow());
                        // "refreshes the values" - maybe clear canvas when it reopens?
                        // if (alchemyNode->plugin) alchemyNode->plugin->clearCanvas();
                    } else {
                        glfwHideWindow(glfwWin->getGLFWWindow());
                    }
                    wasActive = isActive;
                }
            }
        }
    }
    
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

void ofApp::draw() {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        ofBackground(20, 20, 25);
        auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
        if (alchemyNode && alchemyNode->plugin) {
            alchemyNode->plugin->drawPreview(0, 0, ofGetWidth(), ofGetHeight(), inputManager);
        } else {
            auto node = nodeGraph.getNode("alchemy");
            if (node) {
                Pin* outPin = node->getOutputPin("out");
                if (outPin && outPin->textureVal) {
                    ofSetColor(255);
                    outPin->textureVal->draw(0, 0, ofGetWidth(), ofGetHeight());
                }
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
    ofDrawBitmapString("LOOP // MODULAR NODE ENGINE (TAB: toggle GUI)", 20, 32);
    ofPopStyle();

    // Draw Node GUI Canvas
    nodeGui.draw();
    
    // Draw Live Code Console Overlay
    liveConsole.draw();

    // Draw Master Preview Window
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

    // Floating shortcuts reference (F1) - always on top.
    helpOverlay.draw();
    
    // Performance Profiler HUD
    if (showProfiler) {
        ofPushStyle();
        ofFill();
        ofSetColor(10, 10, 14, 220);
        ofDrawRectangle(ofGetWidth() - 350, 0, 350, ofGetHeight());
        
        ofSetColor(0, 255, 255);
        int yPos = 30;
        string header = "PROFILER // " + ofToString((int)ofGetFrameRate()) + " FPS";
        ofDrawBitmapString(header, ofGetWidth() - 330, yPos);
        yPos += 30;
        
        auto nodes = nodeGraph.getSortedNodes();
        
        // Sort copy of nodes by execution time (descending)
        std::vector<std::shared_ptr<Node>> sortedByTime = nodes;
        std::sort(sortedByTime.begin(), sortedByTime.end(), [](const std::shared_ptr<Node>& a, const std::shared_ptr<Node>& b) {
            return a->lastExecutionTimeMs > b->lastExecutionTimeMs;
        });
        
        string reportLog = "\n--- PROFILER REPORT (" + ofToString((int)ofGetFrameRate()) + " FPS) ---\n";
        float totalTime = 0.0f;
        
        for (auto& n : sortedByTime) {
            float ms = n->lastExecutionTimeMs;
            totalTime += ms;
            
            ofColor col = ofColor(255);
            if (ms > 4.0f) col = ofColor(255, 0, 0);       // Critical
            else if (ms > 1.0f) col = ofColor(255, 255, 0); // Warning
            
            ofSetColor(col);
            string line = n->typeName + " [" + n->id + "]: " + ofToString(ms, 3) + " ms";
            ofDrawBitmapString(line, ofGetWidth() - 330, yPos);
            yPos += 20;
            
            reportLog += line + "\n";
        }
        
        ofSetColor(200);
        ofDrawBitmapString("Total Nodes Time: " + ofToString(totalTime, 3) + " ms", ofGetWidth() - 330, yPos + 10);
        reportLog += "Total Nodes Time: " + ofToString(totalTime, 3) + " ms\n";
        
        ofPopStyle();
        
        // Dump report to file every 60 frames so AI agent can read it later
        if (ofGetFrameNum() % 60 == 0) {
            ofBuffer buf;
            buf.set(reportLog.c_str(), reportLog.size());
            ofBufferToFile("profiler_report.txt", buf);
        }
    }
}

void ofApp::onGlobalClear() {
    masterFbo.begin(); ofClear(0, 0, 0, 0); masterFbo.end();
}

void ofApp::keyPressed(int key) {
    // Global Hotkeys (intercepted in ANY window)
    bool isCmd = ofGetKeyPressed(OF_KEY_COMMAND) || ofGetKeyPressed(OF_KEY_CONTROL);
    if (isCmd && (key == 's' || key == 'S' || key == 19)) {
        nodeGraph.saveToJSON("graph_save.json");
        return;
    }

    if (key == OF_KEY_F1) {
        helpOverlay.active = !helpOverlay.active;
        return;
    }
    
    if (key == 'p' || key == 'P') {
        showProfiler = !showProfiler;
        return;
    }

    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
        if (alchemyNode && alchemyNode->plugin && mainWindow) {
            mainWindow->makeCurrent();
            alchemyNode->plugin->keyPressed(key);
            drawingWindow->makeCurrent();
        } else {
            nodeGraph.keyPressed(key);
        }
        return;
    }

    // Main window hotkeys
    if (key == OF_KEY_TAB) {
        nodeGui.active = !nodeGui.active;
        return;
    }

    if (liveConsole.active) {
        liveConsole.keyPressed(key);
        return;
    }

    // Direct performance shortcut routing from Main Window as well:
    auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
    if (alchemyNode && alchemyNode->plugin) {
        if ((key >= '1' && key <= '8') ||
            key == 'h' || key == 'H' ||
            key == 'v' || key == 'V' ||
            key == 'm' || key == 'M' ||
            key == 'x' || key == 'X' ||
            key == 'c' || key == 'C' ||
            key == 'r' || key == 'R' ||
            key == 'k' || key == 'K' ||
            key == 'b' || key == 'B' ||
            key == 'a' || key == 'A' ||
            key == '+' || key == '=' || key == ']' ||
            key == '-' || key == '_' || key == '[' ||
            key == '.' || key == '>' || key == '}' ||
            key == ',' || key == '<' || key == '{' ||
            key == '?' || key == '/' ||
            key == OF_KEY_BACKSPACE || key == OF_KEY_DEL || key == 127 || key == 8 ||
            key == OF_KEY_LEFT || key == OF_KEY_RIGHT || key == OF_KEY_UP || key == OF_KEY_DOWN) {
            alchemyNode->plugin->keyPressed(key);
            return;
        }
    }

    nodeGraph.keyPressed(key);
}

void ofApp::keyReleased(int key) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
        if (alchemyNode && alchemyNode->plugin && mainWindow) {
            mainWindow->makeCurrent();
            alchemyNode->plugin->keyReleased(key);
            drawingWindow->makeCurrent();
        } else {
            nodeGraph.keyReleased(key);
        }
        return;
    }
    nodeGraph.keyReleased(key);
}

void ofApp::mouseMoved(int x, int y) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        drawingWindow->makeCurrent();
    }
}

void ofApp::mouseDragged(int x, int y, int button) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
        if (alchemyNode && alchemyNode->plugin && mainWindow && drawingWindow->getWidth() > 0 && drawingWindow->getHeight() > 0) {
            float fakeX = x * ((float)mainWindow->getWidth() / (float)drawingWindow->getWidth());
            float fakeY = y * ((float)mainWindow->getHeight() / (float)drawingWindow->getHeight());
            mainWindow->makeCurrent();
            alchemyNode->plugin->mouseDragged((int)fakeX, (int)fakeY, button);
            drawingWindow->makeCurrent();
        }
        return;
    }

    if (resizingPreview) {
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

    if (liveConsole.active) return;
    nodeGui.mouseDragged(x, y, button);
}

void ofApp::mousePressed(int x, int y, int button) {
    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
        if (alchemyNode && alchemyNode->plugin && mainWindow && drawingWindow->getWidth() > 0 && drawingWindow->getHeight() > 0) {
            float fakeX = x * ((float)mainWindow->getWidth() / (float)drawingWindow->getWidth());
            float fakeY = y * ((float)mainWindow->getHeight() / (float)drawingWindow->getHeight());
            mainWindow->makeCurrent();
            alchemyNode->plugin->mousePressed((int)fakeX, (int)fakeY, button);
            drawingWindow->makeCurrent();
        }
        return;
    }

    ofRectangle resizeHandle(previewRect.x + previewRect.width - 15, previewRect.y + previewRect.height - 15, 15, 15);
    if (!previewFullscreen && resizeHandle.inside(x, y)) {
        resizingPreview = true;
        return;
    } else if (previewRect.inside(x, y)) {
        uint64_t now = ofGetElapsedTimeMillis();
        if (now - lastPreviewClickTime < 300) {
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

    if (liveConsole.active) return;
    nodeGui.mousePressed(x, y, button);
}

void ofApp::mouseReleased(int x, int y, int button) {
    if (draggingPreview || resizingPreview) {
        draggingPreview = false;
        resizingPreview = false;
        return;
    }

    if (drawingWindow && ofGetCurrentWindow() == drawingWindow) {
        auto alchemyNode = std::dynamic_pointer_cast<AlchemyNode>(nodeGraph.getNode("alchemy"));
        if (alchemyNode && alchemyNode->plugin && mainWindow && drawingWindow->getWidth() > 0 && drawingWindow->getHeight() > 0) {
            float fakeX = x * ((float)mainWindow->getWidth() / (float)drawingWindow->getWidth());
            float fakeY = y * ((float)mainWindow->getHeight() / (float)drawingWindow->getHeight());
            mainWindow->makeCurrent();
            alchemyNode->plugin->mouseReleased((int)fakeX, (int)fakeY, button);
            drawingWindow->makeCurrent();
        }
        return;
    }
    
    if (liveConsole.active) return;
    nodeGui.mouseReleased(x, y, button);
}

void ofApp::mouseEntered(int x, int y) {}

void ofApp::mouseExited(int x, int y) {}

void ofApp::mouseScrolled(int x, int y, float scrollX, float scrollY) {
    nodeGui.mouseScrolled(x, y, scrollY);
}

void ofApp::windowResized(int w, int h) {}

void ofApp::gotMessage(ofMessage msg) {}

void ofApp::dragEvent(ofDragInfo dragInfo) {
    if (!dragInfo.files.empty()) {
        ofFile file(dragInfo.files[0]);
        if (file.isDirectory()) {
            auto folderNode = std::dynamic_pointer_cast<FolderScannerNode>(nodeGraph.getNode("folder_scanner"));
            if (folderNode) {
                folderNode->loadFolder(dragInfo.files[0]);
                ofLogNotice("ofApp") << "Loaded folder via drag: " << dragInfo.files[0];
            }
        } else {
            std::string ext = ofToLower(file.getExtension());
            if (ext == "mp4" || ext == "mov" || ext == "avi" || ext == "mkv") {
                inputManager.loadVideo(dragInfo.files[0]);
                ofLogNotice("ofApp") << "Loaded video via drag: " << dragInfo.files[0];
            }
        }
    }
}
