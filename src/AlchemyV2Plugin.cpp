#include "AlchemyV2Plugin.h"
#include "InputManager.h"

AlchemyV2Plugin::AlchemyV2Plugin() {
    name = "Alchemy";
}

void AlchemyV2Plugin::setup(int width, int height) {
    canvas.setup(width, height);
    canvas.color = fgColor;
    canvas.bgColor = bgColorParam;
    canvas.bgAlpha = bgAlphaParam;
    canvas.lineWidth = lineWidthParam;
    canvas.applyAffects = [this]() { applyAffects(); };

    creates.push_back(std::make_shared<ShapesModule>());
    creates.push_back(std::make_shared<RibbonShapesModule>());
    creates.push_back(std::make_shared<SpeedShapesModule>());
    creates.push_back(std::make_shared<XShapesModule>());
    creates.push_back(std::make_shared<MedianShapesModule>());
    creates.push_back(std::make_shared<ScrawlShapesModule>());
    creates.push_back(std::make_shared<DetachShapesModule>());
    creates.push_back(std::make_shared<SplatterShapesModule>());
    creates.push_back(std::make_shared<InverseShapesModule>());
    creates.push_back(std::make_shared<MicShapesModule>());

    affects.push_back(std::make_shared<MirrorAffect>());
    affects.push_back(std::make_shared<BlindnessAffect>());
    affects.push_back(std::make_shared<DisplaceAffect>());
    affects.push_back(std::make_shared<RandomAffect>());
    affects.push_back(std::make_shared<SmoothAffect>());
    affects.push_back(std::make_shared<GradientAffect>());
    affects.push_back(std::make_shared<ColorSwitcherAffect>());
    affects.push_back(std::make_shared<RepeatAffect>());
    affects.push_back(std::make_shared<LimitAffect>());
    affects.push_back(std::make_shared<MicExpandAffect>());

    for (auto& m : creates) m->canvas = &canvas;
    for (auto& m : affects) m->canvas = &canvas;

    affectActive.assign(affects.size(), false);
    createSetupDone.assign(creates.size(), false);
    affectSetupDone.assign(affects.size(), false);

    affectToggles.setName("Affects");
    for (auto& m : affects) {
        ofParameter<bool> t;
        t.set(m->getName(), false);
        affectToggles.add(t);
    }

    params.setName("Alchemy Vector");
    params.add(active);
    params.add(opacity);
    params.add(blendMode);
    params.add(createSelector);
    params.add(fgColor);
    params.add(alphaParam);
    params.add(lineWidthParam);
    params.add(solidFill);
    params.add(doCycleColor);
    params.add(cycleSpeed);
    params.add(bgColorParam);
    params.add(bgAlphaParam);
    params.add(affectToggles);
    for (auto& m : creates) params.add(m->params);
    for (auto& m : affects) params.add(m->params);

    selectCreate(0);
}

bool AlchemyV2Plugin::colorSwitcherOn() {
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i] && affects[i]->getName() == "Color Switcher") return true;
    }
    return false;
}

void AlchemyV2Plugin::selectCreate(int index) {
    if (index < 0 || index >= (int)creates.size()) return;
    if (index != activeCreate) {
        creates[activeCreate]->deselect();
        canvas.commitShapes();
    }
    activeCreate = index;
    if (!createSetupDone[index]) {
        creates[index]->setup();
        createSetupDone[index] = true;
    } else {
        creates[index]->reselect();
    }
}

void AlchemyV2Plugin::syncAffectToggles() {
    for (size_t i = 0; i < affects.size(); i++) {
        bool wanted = affectToggles.getBool(affects[i]->getName());
        if (wanted != affectActive[i]) {
            affectActive[i] = wanted;
            if (wanted) {
                if (!affectSetupDone[i]) {
                    affects[i]->setup();
                    affectSetupDone[i] = true;
                } else {
                    affects[i]->reselect();
                }
            } else {
                affects[i]->deselect();
            }
        }
    }
}

void AlchemyV2Plugin::applyAffects() {
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->affect();
    }
}

void AlchemyV2Plugin::clearCanvas() {
    canvas.clear();
    creates[activeCreate]->cleared();
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->cleared();
    }
}

void AlchemyV2Plugin::update(InputManager& inputManager) {
    if (createSelector != activeCreate) selectCreate(createSelector);
    syncAffectToggles();

    // Style sync (Color Switcher owns the canvas color while enabled)
    if (doCycleColor) {
        hueValue += cycleSpeed;
        if (hueValue > 255) hueValue = 0;
        ofColor c;
        c.setHsb(hueValue, 255, 255);
        canvas.color = c;
    } else if (!colorSwitcherOn()) {
        canvas.color = fgColor;
        canvas.alpha = alphaParam;
    }
    canvas.lineWidth = lineWidthParam;
    canvas.style = solidFill ? STYLE_FILL : STYLE_STROKE;
    canvas.bgColor = bgColorParam;
    canvas.bgAlpha = bgAlphaParam;

    creates[activeCreate]->update();
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->update();
    }
    applyAffects();
    canvas.render();
}

void AlchemyV2Plugin::draw(ofFbo& renderTarget, InputManager& inputManager) {
    renderTarget.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255);
    canvas.fbo.draw(0, 0, renderTarget.getWidth(), renderTarget.getHeight());
    renderTarget.end();
}

ofParameterGroup& AlchemyV2Plugin::getParameters() {
    return params;
}

void AlchemyV2Plugin::drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
    ofPushStyle();
    ofSetColor(0);
    ofDrawRectangle(x, y, w, h);
    ofSetColor(255);
    ofEnableAlphaBlending();
    canvas.fbo.draw(x, y, w, h);

    // Guides (straight-line preview etc.) scaled into the preview rect
    ofPushMatrix();
    ofTranslate(x, y);
    ofScale(w / canvas.width, h / canvas.height);
    canvas.drawGuides();
    ofPopMatrix();

    ofNoFill();
    ofSetColor(255, 0, 128, 200);
    ofDrawRectangle(x, y, w, h);
    ofSetColor(255);
    ofDrawBitmapString(name, x + 10, y + 20);
    ofPopStyle();
}

glm::vec2 AlchemyV2Plugin::mapToCanvas(int x, int y) {
    float mx = ofMap(x, 0, ofGetCurrentWindow()->getWidth(), 0, canvas.width);
    float my = ofMap(y, 0, ofGetCurrentWindow()->getHeight(), 0, canvas.height);
    return {mx, my};
}

void AlchemyV2Plugin::mousePressed(int x, int y, int button) {
    glm::vec2 p = mapToCanvas(x, y);
    canvas.penDown = true;
    canvas.penLocation = p;
    canvas.penLocationChanged = true;
    creates[activeCreate]->mousePressed(p);
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->mousePressed(p);
    }
    canvas.penLocationChanged = false;
}

void AlchemyV2Plugin::mouseDragged(int x, int y, int button) {
    glm::vec2 p = mapToCanvas(x, y);
    canvas.penLocationChanged = (p != canvas.penLocation);
    canvas.penLocation = p;
    creates[activeCreate]->mouseDragged(p);
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->mouseDragged(p);
    }
    canvas.penLocationChanged = false;
}

void AlchemyV2Plugin::mouseMoved(int x, int y) {
    glm::vec2 p = mapToCanvas(x, y);
    canvas.penLocationChanged = (p != canvas.penLocation);
    canvas.penLocation = p;
    creates[activeCreate]->mouseMoved(p);
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->mouseMoved(p);
    }
}

void AlchemyV2Plugin::mouseReleased(int x, int y, int button) {
    glm::vec2 p = mapToCanvas(x, y);
    canvas.penDown = false;
    creates[activeCreate]->mouseReleased(p);
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->mouseReleased(p);
    }
}

void AlchemyV2Plugin::keyPressed(int key) {
    // Create module selection
    if (key >= '1' && key <= '9') { createSelector = key - '1'; return; }
    if (key == '0') { createSelector = 9; return; }

    // Affect toggles: shift + 1..0
    static const std::string shiftNums = "!@#$%^&*()";
    size_t idx = shiftNums.find((char)key);
    if (idx != std::string::npos && idx < affects.size()) {
        auto t = affectToggles.getBool(affects[idx]->getName());
        t = !t;
        return;
    }

    switch (key) {
        case OF_KEY_BACKSPACE:
        case OF_KEY_DEL:
            clearCanvas();
            return;
        case 'h': { // legacy mirror shortcuts
            auto m = std::dynamic_pointer_cast<MirrorAffect>(affects[0]);
            if (m) {
                m->horizontal = !m->horizontal;
                auto t = affectToggles.getBool(m->getName());
                if (!t) t = true;
            }
            return;
        }
        case 'v': {
            auto m = std::dynamic_pointer_cast<MirrorAffect>(affects[0]);
            if (m) {
                m->vertical = !m->vertical;
                auto t = affectToggles.getBool(m->getName());
                if (!t) t = true;
            }
            return;
        }
        case 'l':
            solidFill = !solidFill;
            return;
        case '+':
        case '=':
            lineWidthParam = std::min(100.0f, lineWidthParam + 1.0f);
            return;
        case '-':
        case '_':
            lineWidthParam = std::max(0.5f, lineWidthParam - 1.0f);
            return;
    }

    creates[activeCreate]->keyPressed(key);
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->keyPressed(key);
    }
}

void AlchemyV2Plugin::keyReleased(int key) {
    creates[activeCreate]->keyReleased(key);
    for (size_t i = 0; i < affects.size(); i++) {
        if (affectActive[i]) affects[i]->keyReleased(key);
    }
}
