// AlcCanvas - C++/openFrameworks port of the shape-list core of
// org.alchemy.core.AlcCanvas (Alchemy project, http://al.chemy.org, GPL v3)
#pragma once
#include "ofMain.h"
#include "AlcShape.h"

class AlcCanvas {
public:
    // Committed shapes, in-progress create shapes, affect-generated shapes,
    // and non-committed guide overlays (drawn on screen, never committed)
    std::vector<std::shared_ptr<AlcShape>> shapes;
    std::vector<std::shared_ptr<AlcShape>> createShapes;
    std::vector<std::shared_ptr<AlcShape>> affectShapes;
    std::vector<std::shared_ptr<AlcShape>> guideShapes;

    // Canvas drawing state
    ofColor color = ofColor::black;
    ofColor bgColor = ofColor::white;
    int bgAlpha = 255; // 0 = transparent canvas (for compositing in VjLoop)
    int alpha = 255;
    int style = STYLE_STROKE;
    float lineWidth = 1.0f;

    // Pen state
    bool penDown = false;
    glm::vec2 penLocation{0, 0};
    bool penLocationChanged = true;

    // Blindness support: when false the visible canvas is frozen
    bool redrawEnabled = true;
    bool forceRedrawRequested = false;

    // Called by commitShapes to run a final affect pass (set by ofApp)
    std::function<void()> applyAffects;

    int width = 0, height = 0;
    ofFbo fbo;

    void setup(int w, int h) {
        width = w; height = h;
        ofFbo::Settings s;
        s.width = w; s.height = h;
        s.internalformat = GL_RGBA;
        s.numSamples = 4; // antialiased vector look
        fbo.allocate(s);
        forceRedrawRequested = true;
    }

    std::shared_ptr<AlcShape> makeShape(glm::vec2 p) {
        auto s = std::make_shared<AlcShape>(p);
        s->applyCanvasStyle(color, alpha, style, lineWidth);
        return s;
    }

    std::shared_ptr<AlcShape> makeShape() {
        auto s = std::make_shared<AlcShape>();
        s->applyCanvasStyle(color, alpha, style, lineWidth);
        return s;
    }

    bool hasCreateShapes() const { return !createShapes.empty(); }
    std::shared_ptr<AlcShape> getCurrentCreateShape() {
        return createShapes.empty() ? nullptr : createShapes.back();
    }
    bool hasAffectShapes() const { return !affectShapes.empty(); }
    std::shared_ptr<AlcShape> getCurrentGuideShape() {
        return guideShapes.empty() ? nullptr : guideShapes.back();
    }
    void setCurrentGuideShape(std::shared_ptr<AlcShape> s) {
        if (guideShapes.empty()) guideShapes.push_back(s);
        else guideShapes.back() = s;
    }
    void removeCurrentGuideShape() {
        if (!guideShapes.empty()) guideShapes.pop_back();
    }

    void commitShapes() {
        // Final affect pass so affectShapes reflect the finished stroke
        // (Java: redraw() applies affects right before commitShapes())
        if (applyAffects) applyAffects();
        shapes.insert(shapes.end(), createShapes.begin(), createShapes.end());
        shapes.insert(shapes.end(), affectShapes.begin(), affectShapes.end());
        createShapes.clear();
        affectShapes.clear();
    }

    void commitAffectShapes() {
        shapes.insert(shapes.end(), affectShapes.begin(), affectShapes.end());
        affectShapes.clear();
    }

    void clear() {
        shapes.clear();
        createShapes.clear();
        affectShapes.clear();
        guideShapes.clear();
        forceRedrawRequested = true;
    }

    void forceRedraw() { forceRedrawRequested = true; }

    // Render all shape lists into the FBO (honouring Blindness freeze)
    void render() {
        if (!redrawEnabled && !forceRedrawRequested) return;
        fbo.begin();
        ofClear(ofColor(bgColor, bgAlpha));
        ofPushStyle();
        for (auto& s : shapes) s->draw();
        for (auto& s : createShapes) s->draw();
        for (auto& s : affectShapes) s->draw();
        ofPopStyle();
        fbo.end();
        forceRedrawRequested = false;
    }

    // Draw the shape lists directly (used for vector PDF export)
    void drawVector() {
        ofPushStyle();
        if (bgAlpha > 0) {
            ofSetColor(ofColor(bgColor, bgAlpha));
            ofDrawRectangle(0, 0, width, height);
        }
        for (auto& s : shapes) s->draw();
        for (auto& s : createShapes) s->draw();
        for (auto& s : affectShapes) s->draw();
        ofPopStyle();
    }

    void drawGuides() {
        ofPushStyle();
        for (auto& s : guideShapes) s->draw();
        ofPopStyle();
    }
};
