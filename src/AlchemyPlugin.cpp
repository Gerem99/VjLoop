#include "AlchemyPlugin.h"
#include "InputManager.h"

AlchemyPlugin::AlchemyPlugin() {
    name = "Alchemy";
}

AlchemyPlugin::~AlchemyPlugin() {}

void AlchemyPlugin::setup(int width, int height) {
    canvasWidth = width;
    canvasHeight = height;
    
    canvas.allocate(canvasWidth, canvasHeight, GL_RGBA);
    canvas.begin();
    ofClear(0, 0, 0, 0);
    canvas.end();

    availableBrushes.clear();
    availableBrushes.push_back(make_shared<RibbonBrush>());       // 0 -> Key 1
    availableBrushes.push_back(make_shared<SplatterBrush>());     // 1 -> Key 2
    availableBrushes.push_back(make_shared<TraceBrush>());        // 2 -> Key 3
    availableBrushes.push_back(make_shared<PressureBrush>());     // 3 -> Key 4
    availableBrushes.push_back(make_shared<SpeedBrush>());        // 4 -> Key 5
    availableBrushes.push_back(make_shared<CalligraphicBrush>()); // 5 -> Key 6
    availableBrushes.push_back(make_shared<DripBrush>());         // 6 -> Key 7
    availableBrushes.push_back(make_shared<CascadeBrush>());      // 7 -> Key 8

    int selector = ofClamp(brushSelector, 0, (int)availableBrushes.size() - 1);
    activeBrush = availableBrushes[selector];

    ribbonBrush = dynamic_pointer_cast<RibbonBrush>(availableBrushes[0]);
    if (ribbonBrush) ribbonBrush->setCanvas(&canvas);

    cascadeBrush = dynamic_pointer_cast<CascadeBrush>(availableBrushes[7]);
    if (cascadeBrush) {
        cascadeBrush->setCanvas(&canvas);
        cascadeBrush->setCanvasSize(canvasWidth, canvasHeight);
    }

    dripBrush = dynamic_pointer_cast<DripBrush>(availableBrushes[6]);
    if (dripBrush) {
        dripBrush->setCanvas(&canvas);
        dripBrush->setCanvasSize(canvasWidth, canvasHeight);
    }

    params.setName("Alchemy Controls");
    params.add(active);
    params.add(opacity);
    params.add(doMirrorH);
    params.add(doMirrorV);
    params.add(colorPicker);
    params.add(doCycleColor);
    params.add(cycleSpeed);
    params.add(brushSelector);
    params.add(brushSensitivity);
    params.add(spatterSize);
    params.add(alphaSlider);
    params.add(blendModeSelector);
}

void AlchemyPlugin::update(InputManager& inputManager) {
    if (doCycleColor) {
        hueValue += cycleSpeed;
        if (hueValue > 255.0f) hueValue = 0.0f;
    }

    if (activeBrush) {
        int selector = ofClamp(brushSelector, 0, (int)availableBrushes.size() - 1);
        activeBrush = availableBrushes[selector];
        activeBrush->update();
    }

    // Keep settling in-flight ribbons, cascades, and drips even when another brush is active
    if (ribbonBrush && activeBrush != ribbonBrush) ribbonBrush->update();
    if (cascadeBrush && activeBrush != cascadeBrush) cascadeBrush->update();
    if (dripBrush && activeBrush != dripBrush) dripBrush->update();
}

void AlchemyPlugin::draw(ofFbo& renderTarget, InputManager& inputManager) {
    renderTarget.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255);
    canvas.draw(0, 0, renderTarget.getWidth(), renderTarget.getHeight());
    renderTarget.end();

    if (ribbonBrush) ribbonBrush->drawOverlay(renderTarget);
    if (cascadeBrush) cascadeBrush->drawOverlay(renderTarget);
}

ofParameterGroup& AlchemyPlugin::getParameters() {
    return params;
}

void AlchemyPlugin::drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
    ofPushStyle();
    ofSetColor(10, 10, 14);
    ofDrawRectangle(x, y, w, h);

    ofSetColor(255);
    ofEnableAlphaBlending();
    canvas.draw(x, y, w, h);

    // Live animating particles/ribbons/cards scaled to preview viewport
    ofPushMatrix();
    ofTranslate(x, y);
    ofScale(w / (float)canvasWidth, h / (float)canvasHeight);
    if (ribbonBrush) ribbonBrush->drawLive();
    if (cascadeBrush) cascadeBrush->drawLive();
    if (dripBrush) dripBrush->drawLive();
    ofPopMatrix();

    // Symmetry Guide Lines (subtle visual indicator for live performance)
    if (doMirrorH) {
        ofSetColor(0, 255, 255, 50);
        ofSetLineWidth(1.0f);
        ofDrawLine(x + w * 0.5f, y, x + w * 0.5f, y + h);
    }
    if (doMirrorV) {
        ofSetColor(255, 0, 128, 50);
        ofSetLineWidth(1.0f);
        ofDrawLine(x, y + h * 0.5f, x + w, y + h * 0.5f);
    }

    // Outer border
    ofNoFill();
    ofSetLineWidth(2.0f);
    ofSetColor(255, 0, 128, 140);
    ofDrawRectangle(x, y, w, h);
    ofFill();

    // ========================================================================
    // Live Performance HUD & Status Bar
    // ========================================================================
    if (showHud) {
        float barH = 34.0f;
        float barY = y + h - barH;
        ofSetColor(8, 8, 12, 210);
        ofDrawRectangle(x, barY, w, barH);
        ofSetColor(255, 0, 128, 120);
        ofSetLineWidth(1.0f);
        ofDrawLine(x, barY, x + w, barY);

        float curX = x + 12.0f;

        // 1. Brush Badge
        int bIdx = ofClamp(brushSelector, 0, (int)availableBrushes.size() - 1);
        string bName = availableBrushes[bIdx]->getName();
        ofSetColor(255, 0, 128);
        ofDrawBitmapString("[" + ofToString(bIdx + 1) + "]", curX, barY + 22);
        curX += 28.0f;

        ofSetColor(255);
        ofDrawBitmapString(ofToUpper(bName), curX, barY + 22);
        curX += 110.0f;

        // 2. Size & Tip Preview
        ofSetColor(140, 140, 150);
        ofDrawBitmapString("SIZE:", curX, barY + 22);
        curX += 45.0f;
        ofSetColor(0, 255, 255);
        ofDrawBitmapString(ofToString(brushSensitivity.get(), 1), curX, barY + 22);
        curX += 40.0f;

        // Tip circle indicator
        ofSetColor(colorPicker.get());
        float tipR = ofClamp(brushSensitivity * 2.0f, 2.0f, 10.0f);
        ofDrawCircle(curX, barY + 17, tipR);
        curX += 24.0f;

        // 3. Spatter Size
        ofSetColor(140, 140, 150);
        ofDrawBitmapString("SPATTER:", curX, barY + 22);
        curX += 68.0f;
        ofSetColor(0, 255, 255);
        ofDrawBitmapString(ofToString((int)spatterSize.get()), curX, barY + 22);
        curX += 40.0f;

        // 4. Mirror Badges
        ofSetColor(doMirrorH ? ofColor(0, 255, 255) : ofColor(70, 70, 80));
        ofDrawBitmapString("MIRROR-H", curX, barY + 22);
        curX += 80.0f;

        ofSetColor(doMirrorV ? ofColor(255, 0, 128) : ofColor(70, 70, 80));
        ofDrawBitmapString("MIRROR-V", curX, barY + 22);
        curX += 85.0f;

        // 5. Blend Mode
        string blendNames[] = {"ALPHA", "MULTIPLY", "SCREEN", "ADD"};
        int bm = ofClamp(blendModeSelector.get(), 0, 3);
        ofSetColor(140, 140, 150);
        ofDrawBitmapString("BLEND:", curX, barY + 22);
        curX += 54.0f;
        ofSetColor(255, 220, 0);
        ofDrawBitmapString(blendNames[bm], curX, barY + 22);
        curX += 75.0f;

        // 6. Color Swatch & Cycle
        ofSetColor(colorPicker.get());
        ofDrawRectangle(curX, barY + 10, 14, 14);
        ofNoFill();
        ofSetColor(255);
        ofDrawRectangle(curX, barY + 10, 14, 14);
        ofFill();
        curX += 22.0f;

        if (doCycleColor) {
            ofSetColor(0, 255, 128);
            ofDrawBitmapString("CYCLE", curX, barY + 22);
        }

        // Cheatsheet hint on right
        ofSetColor(100, 100, 110);
        ofDrawBitmapString("[?] Shortcuts", x + w - 120, barY + 22);
    }

    // ========================================================================
    // Temporary Action Toast Notification Banner
    // ========================================================================
    float elapsedSinceToast = ofGetElapsedTimef() - toastTime;
    if (elapsedSinceToast < 1.8f && !toastMessage.empty()) {
        float alpha = 1.0f;
        if (elapsedSinceToast > 1.2f) {
            alpha = ofMap(elapsedSinceToast, 1.2f, 1.8f, 1.0f, 0.0f);
        }

        float toastW = std::max(220.0f, (float)toastMessage.length() * 9.5f + 40.0f);
        float toastH = 42.0f;
        float toastX = x + (w - toastW) * 0.5f;
        float toastY = y + 24.0f;

        ofFill();
        ofSetColor(12, 12, 18, (unsigned char)(235 * alpha));
        ofDrawRectRounded(toastX, toastY, toastW, toastH, 6.0f);

        ofNoFill();
        ofSetLineWidth(2.0f);
        ofSetColor(255, 0, 128, (unsigned char)(255 * alpha));
        ofDrawRectRounded(toastX, toastY, toastW, toastH, 6.0f);
        ofFill();

        ofSetColor(255, 255, 255, (unsigned char)(255 * alpha));
        ofDrawBitmapString(toastMessage, toastX + 20.0f, toastY + 26.0f);
    }

    // ========================================================================
    // On-Screen Keyboard Cheatsheet Overlay (toggled with '?' or '/')
    // ========================================================================
    if (showCheatsheet) {
        float panelW = std::min(460.0f, w - 40.0f);
        float panelH = std::min(480.0f, h - 60.0f);
        float panelX = x + (w - panelW) * 0.5f;
        float panelY = y + (h - panelH) * 0.5f;

        ofFill();
        ofSetColor(10, 10, 16, 240);
        ofDrawRectRounded(panelX, panelY, panelW, panelH, 8.0f);

        ofNoFill();
        ofSetLineWidth(2.0f);
        ofSetColor(255, 0, 128);
        ofDrawRectRounded(panelX, panelY, panelW, panelH, 8.0f);
        ofFill();

        ofSetColor(255);
        ofDrawBitmapString("ALCHEMY LIVE SHORTCUTS", panelX + 20, panelY + 28);
        ofSetColor(120, 120, 130);
        ofDrawBitmapString("[?] to close", panelX + panelW - 110, panelY + 28);
        ofSetColor(255, 0, 128);
        ofDrawLine(panelX + 20, panelY + 38, panelX + panelW - 20, panelY + 38);

        struct CheatEntry { string key; string desc; };
        vector<CheatEntry> cheats = {
            {"1 - 8", "Direct brush select (Ribbon..Cascade)"},
            {"Tab / Left / Right", "Cycle next / previous brush"},
            {"Backspace / Del / X", "Clear entire canvas"},
            {"H / V", "Toggle Mirror Horizontal / Vertical"},
            {"M", "Cycle Mirror modes (None, H, V, Both)"},
            {"+ / -  or  [ / ]", "Increase / decrease brush size"},
            {"< / >  or  { / }", "Increase / decrease spatter size"},
            {"C", "Toggle auto color cycling"},
            {"R", "Pick random vibrant color palette"},
            {"K", "Toggle White / Black / Color ink"},
            {"B", "Cycle blend mode (Alpha, Add, Screen..)"},
            {"A", "Cycle opacity (100%, 75%, 50%, 25%)"},
            {"? or /", "Toggle this shortcuts panel"}
        };

        float py = panelY + 62.0f;
        for (const auto& c : cheats) {
            ofSetColor(0, 255, 255);
            ofDrawBitmapString(c.key, panelX + 24, py);
            ofSetColor(220, 220, 230);
            ofDrawBitmapString(c.desc, panelX + 175, py);
            py += 22.0f;
        }
    }

    ofPopStyle();
}

void AlchemyPlugin::showToast(const std::string& msg) {
    toastMessage = msg;
    toastTime = ofGetElapsedTimef();
}

void AlchemyPlugin::clearCanvas() {
    canvas.begin();
    ofClear(0, 0, 0, 0);
    canvas.end();
    for (auto& b : availableBrushes) {
        if (b) b->clear();
    }
    showToast("CANVAS CLEARED");
}

void AlchemyPlugin::cycleBrush(int dir) {
    int total = (int)availableBrushes.size();
    if (total == 0) return;
    int next = (brushSelector.get() + dir) % total;
    if (next < 0) next += total;
    brushSelector = next;
    activeBrush = availableBrushes[brushSelector];
    showToast("BRUSH: " + ofToUpper(activeBrush->getName()) + " [" + ofToString(brushSelector.get() + 1) + "]");
}

void AlchemyPlugin::cycleBlendMode() {
    blendModeSelector = (blendModeSelector.get() + 1) % 4;
    std::string modeNames[] = {"ALPHA", "MULTIPLY", "SCREEN", "ADD"};
    showToast("BLEND: " + modeNames[blendModeSelector.get()]);
}

void AlchemyPlugin::cycleAlpha() {
    float cur = alphaSlider.get();
    if (cur > 200.0f) alphaSlider = 180.0f;
    else if (cur > 140.0f) alphaSlider = 120.0f;
    else if (cur > 80.0f) alphaSlider = 60.0f;
    else alphaSlider = 255.0f;
    showToast("ALPHA: " + ofToString((int)(alphaSlider.get() / 255.0f * 100.0f)) + "%");
}

void AlchemyPlugin::randomizeColor() {
    static const ofColor palettes[] = {
        ofColor(255, 255, 255), // Pure White
        ofColor(255, 0, 128),   // Hot Magenta / Neon Pink
        ofColor(0, 255, 255),   // Electric Cyan
        ofColor(0, 255, 128),   // Acid Green
        ofColor(255, 235, 0),   // Vivid Yellow
        ofColor(255, 90, 0),    // Fiery Orange
        ofColor(170, 60, 255),  // Electric Purple
        ofColor(0, 160, 255),   // Vivid Azure
        ofColor(255, 50, 80),   // Crimson
        ofColor(20, 20, 20)     // Jet Black
    };
    static int pIdx = 0;
    pIdx = (pIdx + 1) % (sizeof(palettes) / sizeof(palettes[0]));
    colorPicker = palettes[pIdx];
    lastCustomColor = colorPicker.get();
    doCycleColor = false;
    showToast("COLOR: #" + ofToHex(colorPicker.get().getHex()).substr(2));
}

void AlchemyPlugin::toggleInkContrast() {
    ofColor current = colorPicker.get();
    if (current.r > 240 && current.g > 240 && current.b > 240) {
        // From white -> switch to deep black
        colorPicker = ofColor(15, 15, 15);
        showToast("INK: BLACK");
    } else if (current.r < 30 && current.g < 30 && current.b < 30) {
        // From black -> switch to vibrant accent
        colorPicker = lastCustomColor;
        showToast("INK: ACCENT COLOR");
    } else {
        // From color -> switch to white
        lastCustomColor = current;
        colorPicker = ofColor(255, 255, 255);
        showToast("INK: WHITE");
    }
}

void AlchemyPlugin::keyPressed(int key) {
    // 1. Direct Brush Selection: Keys '1' through '8'
    if (key >= '1' && key <= '8') {
        int idx = key - '1';
        if (idx < (int)availableBrushes.size()) {
            brushSelector = idx;
            activeBrush = availableBrushes[brushSelector];
            showToast("BRUSH: " + ofToUpper(activeBrush->getName()) + " [" + ofToString(idx + 1) + "]");
        }
        return;
    }

    // 2. Brush Cycling: Tab or Left / Right Arrows
    if (key == OF_KEY_TAB || key == OF_KEY_RIGHT) {
        cycleBrush(1);
        return;
    }
    if (key == OF_KEY_LEFT) {
        cycleBrush(-1);
        return;
    }

    // 3. Clear Canvas: Backspace (8), Delete (127), or 'x'/'X'
    if (key == OF_KEY_BACKSPACE || key == OF_KEY_DEL || key == 127 || key == 8 || key == 'x' || key == 'X') {
        clearCanvas();
        return;
    }

    // 4. Mirror Controls
    if (key == 'h' || key == 'H') {
        doMirrorH = !doMirrorH;
        showToast(doMirrorH ? "MIRROR HORIZONTAL: ON" : "MIRROR HORIZONTAL: OFF");
        return;
    }
    if (key == 'v' || key == 'V') {
        doMirrorV = !doMirrorV;
        showToast(doMirrorV ? "MIRROR VERTICAL: ON" : "MIRROR VERTICAL: OFF");
        return;
    }
    if (key == 'm' || key == 'M') {
        if (!doMirrorH && !doMirrorV) {
            doMirrorH = true; doMirrorV = false;
            showToast("MIRROR: HORIZONTAL");
        } else if (doMirrorH && !doMirrorV) {
            doMirrorH = false; doMirrorV = true;
            showToast("MIRROR: VERTICAL");
        } else if (!doMirrorH && doMirrorV) {
            doMirrorH = true; doMirrorV = true;
            showToast("MIRROR: QUAD (H + V)");
        } else {
            doMirrorH = false; doMirrorV = false;
            showToast("MIRROR: OFF");
        }
        return;
    }

    // 5. Brush Size / Sensitivity: + / = / ] / UP and - / _ / [ / DOWN
    if (key == '+' || key == '=' || key == ']' || key == OF_KEY_UP) {
        brushSensitivity = std::min(30.0f, brushSensitivity.get() + 0.5f);
        showToast("SIZE: " + ofToString(brushSensitivity.get(), 1));
        return;
    }
    if (key == '-' || key == '_' || key == '[' || key == OF_KEY_DOWN) {
        brushSensitivity = std::max(0.2f, brushSensitivity.get() - 0.5f);
        showToast("SIZE: " + ofToString(brushSensitivity.get(), 1));
        return;
    }

    // 6. Spatter Size: . / > / } and , / < / {
    if (key == '.' || key == '>' || key == '}') {
        spatterSize = std::min(60.0f, spatterSize.get() + 2.0f);
        showToast("SPATTER: " + ofToString((int)spatterSize.get()));
        return;
    }
    if (key == ',' || key == '<' || key == '{') {
        spatterSize = std::max(0.0f, spatterSize.get() - 2.0f);
        showToast("SPATTER: " + ofToString((int)spatterSize.get()));
        return;
    }

    // 7. Color Controls
    if (key == 'c' || key == 'C') {
        doCycleColor = !doCycleColor;
        showToast(doCycleColor ? "COLOR CYCLING: ON" : "COLOR CYCLING: OFF");
        return;
    }
    if (key == 'r' || key == 'R') {
        randomizeColor();
        return;
    }
    if (key == 'k' || key == 'K') {
        toggleInkContrast();
        return;
    }

    // 8. Blend Mode Cycling
    if (key == 'b' || key == 'B') {
        cycleBlendMode();
        return;
    }

    // 9. Opacity / Alpha Cycling
    if (key == 'a' || key == 'A') {
        cycleAlpha();
        return;
    }

    // 10. Help Cheatsheet Overlay
    if (key == '?' || key == '/') {
        showCheatsheet = !showCheatsheet;
        showToast(showCheatsheet ? "CHEATSHEET: OPEN" : "CHEATSHEET: CLOSED");
        return;
    }
}

void AlchemyPlugin::keyReleased(int key) {}

void AlchemyPlugin::mousePressed(int x, int y, int button) {
    float curW = ofGetCurrentWindow()->getWidth();
    float curH = ofGetCurrentWindow()->getHeight();
    if (curW <= 0) curW = canvasWidth;
    if (curH <= 0) curH = canvasHeight;

    float mx = ofMap(x, 0, curW, 0, canvasWidth);
    float my = ofMap(y, 0, curH, 0, canvasHeight);
    
    lastMousePoint_main = ofPoint(mx, my);
    lastMousePoint_mirrorH = ofPoint(canvasWidth - mx, my);
    lastMousePoint_mirrorV = ofPoint(mx, canvasHeight - my);
    lastMousePoint_mirrorHV = ofPoint(canvasWidth - mx, canvasHeight - my);
    
    if (activeBrush) {
        activeBrush->setup();
        ofColor c = colorPicker;
        if (doCycleColor) c.setHsb(hueValue, 255, 255);
        c.a = alphaSlider;
        ofBlendMode mode = OF_BLENDMODE_ALPHA;
        switch(blendModeSelector) {
            case 1: mode = OF_BLENDMODE_MULTIPLY; break;
            case 2: mode = OF_BLENDMODE_SCREEN; break;
            case 3: mode = OF_BLENDMODE_ADD; break;
        }
        activeBrush->updateSettings(c, brushSensitivity, mode);
    }
}

void AlchemyPlugin::mouseReleased(int x, int y, int button) {
    if (!activeBrush) return;

    float curW = ofGetCurrentWindow()->getWidth();
    float curH = ofGetCurrentWindow()->getHeight();
    if (curW <= 0) curW = canvasWidth;
    if (curH <= 0) curH = canvasHeight;

    float mx = ofMap(x, 0, curW, 0, canvasWidth);
    float my = ofMap(y, 0, curH, 0, canvasHeight);
    ofPoint p(mx, my);

    activeBrush->mouseReleased(p);
    
    if (doMirrorH) {
        activeBrush->mouseReleased(ofPoint(canvasWidth - p.x, p.y));
    }
    if (doMirrorV) {
        activeBrush->mouseReleased(ofPoint(p.x, canvasHeight - p.y));
    }
    if (doMirrorH && doMirrorV) {
        activeBrush->mouseReleased(ofPoint(canvasWidth - p.x, canvasHeight - p.y));
    }
}

void AlchemyPlugin::mouseDragged(int x, int y, int button) {
    float curW = ofGetCurrentWindow()->getWidth();
    float curH = ofGetCurrentWindow()->getHeight();
    if (curW <= 0) curW = canvasWidth;
    if (curH <= 0) curH = canvasHeight;

    float mx = ofMap(x, 0, curW, 0, canvasWidth);
    float my = ofMap(y, 0, curH, 0, canvasHeight);
    ofPoint current_p(mx, my);

    float totalDist = ofDist(lastMousePoint_main.x, lastMousePoint_main.y, current_p.x, current_p.y);
    ofColor c = colorPicker;
    if (doCycleColor) c.setHsb(hueValue, 255, 255);
    c.a = alphaSlider;

    ofBlendMode mode = OF_BLENDMODE_ALPHA;
    switch(blendModeSelector) {
        case 1: mode = OF_BLENDMODE_MULTIPLY; break;
        case 2: mode = OF_BLENDMODE_SCREEN; break;
        case 3: mode = OF_BLENDMODE_ADD; break;
    }

    if (!activeBrush) return;

    float spacing = std::max(2.0f, brushSensitivity * 0.5f);
    int steps = ofClamp((int)(totalDist / spacing), 1, 32);
    float speed = totalDist;

    canvas.begin();
    ofPushStyle();
    ofSetCircleResolution(12);
    ofEnableBlendMode(mode);

    ofPoint prevMain = lastMousePoint_main;
    ofPoint prevH = lastMousePoint_mirrorH;
    ofPoint prevV = lastMousePoint_mirrorV;
    ofPoint prevHV = lastMousePoint_mirrorHV;

    for (int i = 1; i <= steps; i++) {
        float t = (float)i / (float)steps;
        ofPoint p = lastMousePoint_main * (1.0f - t) + current_p * t;

        activeBrush->draw(canvas, p, prevMain, speed, c, brushSensitivity, spatterSize, mode);
        prevMain = p;

        if (doMirrorH) {
            ofPoint mh(canvasWidth - p.x, p.y);
            activeBrush->draw(canvas, mh, prevH, speed, c, brushSensitivity, spatterSize, mode);
            prevH = mh;
        }
        if (doMirrorV) {
            ofPoint mv(p.x, canvasHeight - p.y);
            activeBrush->draw(canvas, mv, prevV, speed, c, brushSensitivity, spatterSize, mode);
            prevV = mv;
        }
        if (doMirrorH && doMirrorV) {
            ofPoint mhv(canvasWidth - p.x, canvasHeight - p.y);
            activeBrush->draw(canvas, mhv, prevHV, speed, c, brushSensitivity, spatterSize, mode);
            prevHV = mhv;
        }
    }

    ofDisableBlendMode();
    ofPopStyle();
    canvas.end();

    lastMousePoint_main = current_p;
    lastMousePoint_mirrorH = prevH;
    lastMousePoint_mirrorV = prevV;
    lastMousePoint_mirrorHV = prevHV;
}
