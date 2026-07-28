// AlcShape - C++/openFrameworks port of org.alchemy.core.AlcShape
// from the Alchemy project (http://al.chemy.org), GPL v3.
// Copyright (c) 2007-2010 Karl D.D. Willis (original Java)
#pragma once
#include "ofMain.h"

enum AlcStyle { STYLE_STROKE = 1, STYLE_FILL = 2 };

struct AlcSeg {
    enum Type { MOVE, LINE, QUAD, CUBIC, CLOSE } type;
    glm::vec2 c1, c2, p; // QUAD uses c1 as its single control point
};

class AlcShape {
public:
    std::vector<AlcSeg> segs;
    ofColor color = ofColor::black;
    int alpha = 255;
    int style = STYLE_STROKE;
    float lineWidth = 1.0f;

    // Gradient paint (color1 at gradP1 -> color2 at gradP2, clamped)
    bool hasGradient = false;
    glm::vec2 gradP1, gradP2;
    ofColor gradC1, gradC2;

    // Spine for variable-width lines
    std::vector<glm::vec2> spine;
    std::vector<float> spineWidth;

    glm::vec2 lastPoint{0, 0};
    bool hasLastPoint = false;
    int totalPoints = 0;
    bool pathClosed = false;
    bool penShape = false;

    static bool lineSmoothing;

    // Matches the Java constants
    static constexpr int startPoints = 5;
    static constexpr float minDistance = 5.0f;
    static constexpr float minDistanceSpine = 3.0f;

    AlcShape() {}
    // Java: moveTo + totalPoints++ + savePoints (ends with totalPoints == 2)
    AlcShape(glm::vec2 p) {
        segs.push_back({AlcSeg::MOVE, {}, {}, p});
        totalPoints = 1;
        savePoints(p);
        markDirty();
    }

    void applyCanvasStyle(ofColor c, int a, int st, float lw) {
        alpha = a; color = c; style = st; lineWidth = std::max(0.0f, lw);
    }

    void curveTo(glm::vec2 p);
    void lineTo(glm::vec2 p);
    void moveTo(glm::vec2 p) { segs.push_back({AlcSeg::MOVE, {}, {}, p}); markDirty(); }
    void closePath() { segs.push_back({AlcSeg::CLOSE, {}, {}, {}}); pathClosed = true; markDirty(); }
    void quadTo(glm::vec2 ctrl, glm::vec2 p) { segs.push_back({AlcSeg::QUAD, ctrl, {}, p}); markDirty(); }
    void cubicTo(glm::vec2 c1, glm::vec2 c2, glm::vec2 p) { segs.push_back({AlcSeg::CUBIC, c1, c2, p}); markDirty(); }

    // Reset the path to a single moveTo, keeping style (Java setPoint)
    void setPoint(glm::vec2 p) {
        segs.clear();
        segs.push_back({AlcSeg::MOVE, {}, {}, p});
        totalPoints = 1;
        pathClosed = false;
        markDirty();
    }

    void spineTo(glm::vec2 p, float width, bool penLocationChanged);
    void createSpine();
    bool hasSpine() const { return !spine.empty(); }

    // Transforms (applied to every coordinate incl. control points)
    void move(float dx, float dy);
    void scale(float sx, float sy);                 // about origin
    void scaleAbout(float s, glm::vec2 centre);
    void rotate(float theta);                       // about bounds centre
    void reflectH(float axisX);                     // x' = 2*axis - x
    void reflectV(float axisY);

    // Simple endpoint list (Java getPoints)
    std::vector<glm::vec2> getPoints() const;
    void setFromPoints(const std::vector<glm::vec2>& pts); // moveTo + lineTo chain

    ofRectangle getBounds() const;
    bool contains(glm::vec2 pt) const;

    void savePoints(glm::vec2 p) { totalPoints++; lastPoint = p; hasLastPoint = true; penShape = true; }

    glm::vec2 currentPoint() const; // last coordinate of the path

    static glm::vec2 rightAngle(glm::vec2 p1, glm::vec2 p2, float distance) {
        float angle = atan2f(p1.y - p2.y, p1.x - p2.x) - glm::half_pi<float>();
        return {p1.x + distance * cosf(angle), p1.y + distance * sinf(angle)};
    }

    std::shared_ptr<AlcShape> clone() const { return std::make_shared<AlcShape>(*this); }

    void draw();
    void markDirty() { dirty = true; }

private:
    ofPath cache;
    bool dirty = true;
    void rebuild();
    void drawGradient();
    void drawThickStroke(ofColor c);
    ofColor gradientColorAt(glm::vec2 v) const;
    ofPolyline sampled() const;
};
