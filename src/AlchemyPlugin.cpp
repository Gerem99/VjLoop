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

    availableBrushes.push_back(make_shared<RibbonBrush>());
    availableBrushes.push_back(make_shared<SplatterBrush>());
    availableBrushes.push_back(make_shared<TraceBrush>());
    availableBrushes.push_back(make_shared<PressureBrush>());
    availableBrushes.push_back(make_shared<SpeedBrush>());
    availableBrushes.push_back(make_shared<CalligraphicBrush>());
    availableBrushes.push_back(make_shared<DripBrush>());
    availableBrushes.push_back(make_shared<CascadeBrush>());

    if (!availableBrushes.empty()) {
        activeBrush = availableBrushes[brushSelector];
    }
    ribbonBrush = dynamic_pointer_cast<RibbonBrush>(availableBrushes[0]);
    if (ribbonBrush) ribbonBrush->setCanvas(&canvas);
    cascadeBrush = dynamic_pointer_cast<CascadeBrush>(availableBrushes[7]);
    if (cascadeBrush) {
        cascadeBrush->setCanvas(&canvas);
        cascadeBrush->setCanvasSize(canvasWidth, canvasHeight);
    }
    dripBrush = dynamic_pointer_cast<DripBrush>(availableBrushes[6]);
    if (dripBrush) dripBrush->setCanvas(&canvas);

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
        if (hueValue > 255) hueValue = 0;
    }

    if (activeBrush) {
        int selector = ofClamp(brushSelector, 0, availableBrushes.size() - 1);
        activeBrush = availableBrushes[selector];
        activeBrush->update();
    }
    // Keep settling/baking ribbon strands, cascade cards, and drips even while
    // another brush is selected, so switching tools mid-animation doesn't
    // leave them frozen in mid-air.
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

    // Ribbon strands / cascade cards still animating (not yet baked into the
    // persistent canvas) are drawn live on top every frame.
    if (ribbonBrush) ribbonBrush->drawOverlay(renderTarget);
    if (cascadeBrush) cascadeBrush->drawOverlay(renderTarget);
}

ofParameterGroup& AlchemyPlugin::getParameters() {
    return params;
}

void AlchemyPlugin::drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
    ofPushStyle();
    ofSetColor(0);
    ofDrawRectangle(x, y, w, h);
    ofSetColor(255);
    ofEnableAlphaBlending();
    canvas.draw(x, y, w, h);

    // Live ribbon/cascade/drip animation, scaled from canvas-pixel space into
    // whatever rect this preview is drawn at. Without this, the dedicated
    // Alchemy drawing window (and the dashboard thumbnail) only ever showed
    // the already-baked canvas - so drawing a ribbon looked like nothing was
    // happening until it "popped in" on the master output once it settled.
    ofPushMatrix();
    ofTranslate(x, y);
    ofScale(w / canvasWidth, h / canvasHeight);
    if (ribbonBrush) ribbonBrush->drawLive();
    if (cascadeBrush) cascadeBrush->drawLive();
    ofPopMatrix();

    ofNoFill();
    ofSetColor(255, 0, 128, 200);
    ofDrawRectangle(x, y, w, h);
    ofSetColor(255);
    ofDrawBitmapString(name, x + 10, y + 20);
    ofPopStyle();
}

void AlchemyPlugin::keyPressed(int key) {
    if(key == 'h') doMirrorH = !doMirrorH;
    if(key == 'v') doMirrorV = !doMirrorV;
    if(key == OF_KEY_BACKSPACE) {
        canvas.begin();
        ofClear(0, 0, 0, 0);
        canvas.end();
    }
    if (key >= '1' && key <= '1' + (int)availableBrushes.size() - 1) {
        brushSelector = key - '1';
    }
    if (key == '+' || key == '=') {
        brushSensitivity = std::min(brushSensitivity + 0.5f, 20.0f);
    }
    if (key == '-' || key == '_') {
        brushSensitivity = std::max(brushSensitivity - 0.5f, 0.1f);
    }
}

void AlchemyPlugin::mousePressed(int x, int y, int button) {
    // If we're coming from the drawing window, coordinates are already 0-1920, 0-1080
    // If from main window, they are raw. 
    // We should map from window size to canvas size.
    float mx = ofMap(x, 0, ofGetCurrentWindow()->getWidth(), 0, canvasWidth);
    float my = ofMap(y, 0, ofGetCurrentWindow()->getHeight(), 0, canvasHeight);
    
    lastMousePoint_main = ofPoint(mx, my);
    lastMousePoint_mirrorH = ofPoint(canvasWidth - mx, my);
    lastMousePoint_mirrorV = ofPoint(mx, canvasHeight - my);
    lastMousePoint_mirrorHV = ofPoint(canvasWidth - mx, canvasHeight - my);
    
    if (activeBrush) activeBrush->setup();
}

void AlchemyPlugin::mouseReleased(int x, int y, int button) {
    // Called unconditionally (not just on the active brush) so a ribbon
    // strand still being dragged always lets go of the cursor even if the
    // brush selector got changed mid-drag - it doesn't have to wait on
    // RibbonBrush's own auto-release safety-net timeout.
    if (ribbonBrush) ribbonBrush->mouseReleased();
}

void AlchemyPlugin::mouseDragged(int x, int y, int button) {
    float mx = ofMap(x, 0, ofGetCurrentWindow()->getWidth(), 0, canvasWidth);
    float my = ofMap(y, 0, ofGetCurrentWindow()->getHeight(), 0, canvasHeight);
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

    // Sub-step fast drags so brushes stamp continuously instead of leaving
    // gaps between dabs when OS mouse-move events land several pixels apart.
    // `speed` stays the real distance covered by this whole event (matching
    // the original per-event semantics) - dividing it by `steps` would flatten
    // it to a near-constant value regardless of actual drag speed, which is
    // what made Pressure (size-by-speed) and Speed (brightness-by-speed)
    // stop reacting to anything and look identical to Trace.
    // Capped at 32: uncapped, a fast swipe (totalDist in the hundreds of px)
    // at the default 2px spacing could hit 100+ sub-steps, each calling
    // activeBrush->draw() up to 4x for mirrors - for Splatter's 40-circles-
    // per-call that's thousands of immediate-mode draws from a single mouse
    // event, which is what made the whole plugin feel sluggish on any brisk
    // stroke. A few missed dabs on an extreme-speed swipe is a fine trade
    // for not tanking the frame rate.
    float spacing = std::max(2.0f, brushSensitivity * 0.5f);
    int steps = ofClamp((int)(totalDist / spacing), 1, 32);
    float speed = totalDist;

    // One begin/end + one blend-mode toggle for the whole event (main + up to
    // 3 mirrors, times however many sub-steps) instead of each brush->draw()
    // call opening/closing the FBO and blend state on its own.
    // No ofEnableSmoothing() here - the original Alchemy is unfiltered Java2D,
    // and matching its raw/jagged look means staying hard-edged, not anti-aliased.
    canvas.begin();
    ofPushStyle();
    // Every ofDrawCircle call re-tessellates a fresh polygon at the current
    // circle resolution (default ~22 segments) - each dab is a real heap
    // allocation + vertex build, not free. A lower-poly circle also reads as
    // more "unfiltered lo-fi Java2D", not less, so this is a pure win here.
    // ofPushStyle/ofPopStyle save and restore it, so this can't leak into any
    // other plugin's circles.
    ofSetCircleResolution(10);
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
