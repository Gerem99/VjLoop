// Create modules - C++/openFrameworks ports of org.alchemy.create.*
// from the Alchemy project (http://al.chemy.org), GPL v3.
// Copyright (c) 2007-2010 Karl D.D. Willis (original Java)
#pragma once
#include "AlcModule.h"
#include "AlcMicrophone.h"

//////////////////////////////////////////////////////////////
// SHAPES - plain pen: freeform curves or straight lines
//////////////////////////////////////////////////////////////
class ShapesModule : public AlcModule {
public:
    ofParameter<bool> straightShapes{"Straight Lines", false};
    ofParameter<bool> outlineMode{"Outline Mode", false};

    bool firstClick = true;
    bool secondClick = false;
    glm::vec2 lastPt;
    bool hasLastPt = false;
    int guideSize = -1;
    std::vector<AlcSeg> secondPath;
    bool hasSecondPath = false;
    uint64_t lastPressTime = 0;

    ShapesModule() {
        params.setName("Shapes");
        params.add(straightShapes);
        params.add(outlineMode);
    }
    std::string getName() override { return "Shapes"; }

    void cleared() override { reset(); }
    void reselect() override { reset(); }

    void reset() {
        hasLastPt = false;
        firstClick = true;
        secondClick = false;
        hasSecondPath = false;
        if (guideSize > 0) canvas->guideShapes.clear();
        guideSize = -1;
    }

    void mousePressed(glm::vec2 p) override {
        // Double click commits straight-line shapes
        uint64_t now = ofGetElapsedTimeMillis();
        if (now - lastPressTime < 300) {
            reset();
            canvas->commitShapes();
            lastPressTime = now;
            return;
        }
        lastPressTime = now;

        if (!straightShapes) {
            auto shape = canvas->makeShape(p);
            if (outlineMode && canvas->style == STYLE_FILL) shape->style = STYLE_STROKE;
            canvas->createShapes.push_back(shape);
        }
    }

    void mouseMoved(glm::vec2 p) override {
        // Guide line for straight-line mode
        if (straightShapes && !firstClick && hasLastPt) {
            auto guide = std::make_shared<AlcShape>();
            guide->moveTo(lastPt);
            guide->segs.push_back({AlcSeg::LINE, {}, {}, p});
            guide->applyCanvasStyle(ofColor(0, 255, 255), 100, STYLE_STROKE, 1);
            if (guideSize == (int)canvas->guideShapes.size()) {
                if (hasSecondPath) {
                    guide->segs.insert(guide->segs.end(), secondPath.begin(), secondPath.end());
                    guide->markDirty();
                }
                canvas->setCurrentGuideShape(guide);
            } else if (guideSize == -1) {
                canvas->guideShapes.push_back(guide);
                guideSize = (int)canvas->guideShapes.size();
            } else {
                reset();
            }
        }
    }

    void mouseDragged(glm::vec2 p) override {
        if (!straightShapes) {
            if (canvas->hasCreateShapes()) canvas->getCurrentCreateShape()->curveTo(p);
        } else {
            mouseMoved(p);
        }
    }

    void mouseReleased(glm::vec2 p) override {
        if (straightShapes) {
            if (firstClick) {
                canvas->createShapes.push_back(canvas->makeShape(p));
                firstClick = false;
                if (canvas->style == STYLE_FILL) secondClick = true;
            } else if (secondClick) {
                if (!(hasLastPt && p == lastPt)) {
                    secondClick = false;
                    if (guideSize - 1 >= 0 && guideSize - 1 < (int)canvas->guideShapes.size()) {
                        canvas->guideShapes[guideSize - 1]->lineTo(p);
                    }
                    if (auto g = canvas->getCurrentGuideShape()) {
                        secondPath = g->segs;
                        hasSecondPath = true;
                    }
                    if (canvas->hasCreateShapes()) canvas->getCurrentCreateShape()->lineTo(p);
                }
            } else {
                hasSecondPath = false;
                if (canvas->hasCreateShapes()) canvas->getCurrentCreateShape()->lineTo(p);
            }
            lastPt = p;
            hasLastPt = true;
        } else {
            if (canvas->hasCreateShapes()) {
                auto shape = canvas->getCurrentCreateShape();
                shape->lineTo(p);
                if (outlineMode && canvas->style == STYLE_FILL) shape->style = STYLE_FILL;
            }
            canvas->commitShapes();
        }
    }
};

//////////////////////////////////////////////////////////////
// MEDIAN SHAPES - draws the median between two drawn gestures
//////////////////////////////////////////////////////////////
class MedianShapesModule : public AlcModule {
public:
    bool captureControlGesture = true;
    std::vector<glm::vec2> controlShapePoints, controlShapePointsBuffer;
    int pointCount = 0;

    MedianShapesModule() { params.setName("Median Shapes"); }
    std::string getName() override { return "Median Shapes"; }
    void cleared() override { captureControlGesture = true; }

    void mousePressed(glm::vec2 p) override {
        if (captureControlGesture) {
            controlShapePoints.clear();
            canvas->createShapes.push_back(canvas->makeShape(p));
            controlShapePoints.push_back(p);
        } else {
            if (controlShapePoints.empty()) { captureControlGesture = true; return; }
            glm::vec2 controlOrigin = controlShapePoints[0];
            pointCount = 0;
            glm::vec2 originDifference = p - (p - controlOrigin) * 0.5f;
            canvas->createShapes.push_back(canvas->makeShape(originDifference));
            controlShapePointsBuffer.push_back(p);
            canvas->createShapes.push_back(canvas->makeShape(p));
        }
    }

    void mouseDragged(glm::vec2 p) override {
        if (!canvas->hasCreateShapes()) return;
        if (captureControlGesture) {
            canvas->getCurrentCreateShape()->curveTo(p);
            controlShapePoints.push_back(p);
        } else {
            pointCount++;
            if ((int)controlShapePoints.size() > pointCount) {
                glm::vec2 controlPoint = controlShapePoints[pointCount];
                glm::vec2 tempPoint = p - (p - controlPoint) * 0.5f;
                if (canvas->createShapes.size() >= 2) {
                    canvas->createShapes[canvas->createShapes.size() - 2]->curveTo(tempPoint);
                }
            }
            controlShapePointsBuffer.push_back(p);
            canvas->getCurrentCreateShape()->curveTo(p);
        }
    }

    void mouseReleased(glm::vec2 p) override {
        if (!canvas->hasCreateShapes()) return;
        if (captureControlGesture) {
            captureControlGesture = false;
            canvas->getCurrentCreateShape()->lineTo(p);
            canvas->commitShapes();
            controlShapePoints.push_back(p);
        } else {
            controlShapePoints = controlShapePointsBuffer;
            controlShapePointsBuffer.clear();
            canvas->commitShapes();
        }
    }
};

//////////////////////////////////////////////////////////////
// SPEED SHAPES - the line extends with cursor speed
//////////////////////////////////////////////////////////////
class SpeedShapesModule : public AlcModule {
public:
    ofParameter<int> multiplier{"Speed", 15, 0, 35};
    ofParameter<bool> freeform{"Curved Line", true};
    glm::vec2 oldP;
    bool hasOldP = false;

    SpeedShapesModule() {
        params.setName("Speed Shapes");
        params.add(multiplier);
        params.add(freeform);
    }
    std::string getName() override { return "Speed Shapes"; }

    void mousePressed(glm::vec2 p) override {
        canvas->createShapes.push_back(canvas->makeShape(p));
        oldP = p;
        hasOldP = true;
    }

    void mouseDragged(glm::vec2 p) override {
        if (!canvas->hasCreateShapes() || !hasOldP) return;
        float speed = (fabsf(p.x - oldP.x) + fabsf(p.y - oldP.y)) / 2.0f;
        glm::vec2 pt = getAngle(p, oldP, speed);
        if (freeform) canvas->getCurrentCreateShape()->curveTo(pt);
        else canvas->getCurrentCreateShape()->lineTo(pt);
        oldP = p;
    }

    void mouseReleased(glm::vec2 p) override {
        hasOldP = false;
        canvas->commitShapes();
    }

    glm::vec2 getAngle(glm::vec2 p1, glm::vec2 p2, float distance) {
        float adjusted = distance * multiplier;
        float angle = atan2f(p1.y - p2.y, p1.x - p2.x);
        return {p1.x + adjusted * cosf(angle), p1.y + adjusted * sinf(angle)};
    }
};

//////////////////////////////////////////////////////////////
// X SHAPES - tapered organic lines from perpendicular offsets
//////////////////////////////////////////////////////////////
class XShapesModule : public AlcModule {
public:
    ofParameter<int> distance{"Distance", 50, 0, 100};
    glm::vec2 oldP;
    bool hasOldP = false;
    std::vector<int> averageSpeed;
    int counter = 0;

    XShapesModule() {
        params.setName("X Shapes");
        params.add(distance);
    }
    std::string getName() override { return "X Shapes"; }

    void mousePressed(glm::vec2 p) override {
        canvas->createShapes.push_back(canvas->makeShape(p));
        hasOldP = false;
    }

    void mouseDragged(glm::vec2 p) override {
        if (!hasOldP) { oldP = p; hasOldP = true; }
        if (!canvas->hasCreateShapes()) return;
        float speed = getAverageCursorSpeed(p, oldP);
        float points = canvas->getCurrentCreateShape()->totalPoints * 0.01f;
        glm::vec2 pt = getAngle(p, oldP, points + speed / 2.0f);
        canvas->getCurrentCreateShape()->lineTo(pt);
        oldP = p;
    }

    void mouseReleased(glm::vec2 p) override {
        hasOldP = false;
        canvas->commitShapes();
    }

    float getAverageCursorSpeed(glm::vec2 p1, glm::vec2 p2) {
        int speed = (int)(fabsf(p1.x - p2.x) + fabsf(p1.y - p2.y));
        int slot = counter % 10;
        if (averageSpeed.size() > 10000) averageSpeed.resize(1000);
        averageSpeed.insert(averageSpeed.begin() + std::min<size_t>(slot, averageSpeed.size()), speed);
        counter++;
        long sum = 0;
        for (int s : averageSpeed) sum += s;
        return (float)(sum / (long)averageSpeed.size());
    }

    glm::vec2 getAngle(glm::vec2 p2, glm::vec2 p1, float dist) {
        float adjusted = dist * (distance / 2.0f);
        float angle = atan2f(p1.y - p2.y, p1.x - p2.x) - glm::half_pi<float>();
        return {p1.x + adjusted * cosf(angle), p1.y + adjusted * sinf(angle)};
    }
};

//////////////////////////////////////////////////////////////
// SCRAWL SHAPES - noisy scrawled path between cursor samples
//////////////////////////////////////////////////////////////
class ScrawlShapesModule : public AlcModule {
public:
    ofParameter<int> flow{"Flow", 10, 1, 25};
    ofParameter<int> detail{"Detail", 10, 2, 50};
    ofParameter<int> noise{"Noise", 10, 1, 50};
    glm::vec2 oldP;
    int count = 0;

    ScrawlShapesModule() {
        params.setName("Scrawl Shapes");
        params.add(flow);
        params.add(detail);
        params.add(noise);
    }
    std::string getName() override { return "Scrawl Shapes"; }

    void mousePressed(glm::vec2 p) override {
        canvas->createShapes.push_back(canvas->makeShape(p));
        oldP = p;
    }

    void mouseDragged(glm::vec2 p) override {
        if (count % flow == 0) {
            scrawl(oldP, p, detail, (float)noise);
            oldP = p;
        }
        count++;
    }

    void mouseReleased(glm::vec2 p) override { canvas->commitShapes(); }

    void scrawl(glm::vec2 p1, glm::vec2 p2, int steps, float noiseAmt) {
        // Integer steps like the Java original (integer division and all)
        int xStep = ((int)p2.x - (int)p1.x) / steps;
        int yStep = ((int)p2.y - (int)p1.y) / steps;
        auto shape = canvas->getCurrentCreateShape();
        if (!shape) return;
        int p1x = (int)p1.x;
        int p1y = (int)p1.y;
        for (int i = 0; i < steps - 1; i++) {
            p1x += xStep + (int)ofRandom(-noiseAmt, noiseAmt);
            p1y += yStep + (int)ofRandom(-noiseAmt, noiseAmt);
            shape->curveTo({(float)p1x, (float)p1y});
        }
    }
};

//////////////////////////////////////////////////////////////
// DETACH SHAPES - draws offset behind the cursor
//////////////////////////////////////////////////////////////
class DetachShapesModule : public AlcModule {
public:
    ofParameter<int> distance{"Distance", 100, 0, 300};
    double x = 100, y = 100;
    bool newPath = false;

    DetachShapesModule() {
        params.setName("Detach Shapes");
        params.add(distance);
    }
    std::string getName() override { return "Detach Shapes"; }

    void mousePressed(glm::vec2 p) override { newPath = true; }

    void mouseDragged(glm::vec2 p) override {
        double angle1 = atan2(p.y - y, p.x - x);
        x = p.x - cos(angle1) * distance;
        y = p.y - sin(angle1) * distance;
        glm::vec2 newPt((float)x, (float)y);
        if (newPath) {
            canvas->createShapes.push_back(canvas->makeShape(newPt));
            newPath = false;
        } else if (canvas->hasCreateShapes()) {
            canvas->getCurrentCreateShape()->curveTo(newPt);
        }
    }

    void mouseReleased(glm::vec2 p) override { canvas->commitShapes(); }
};

//////////////////////////////////////////////////////////////
// INVERSE SHAPES - draws when the mouse is UP, commits on click
//////////////////////////////////////////////////////////////
class InverseShapesModule : public AlcModule {
public:
    bool moveTo = true;
    bool mouseUp = true;

    InverseShapesModule() { params.setName("Inverse Shapes"); }
    std::string getName() override { return "Inverse Shapes"; }

    void reselect() override { mouseUp = true; moveTo = true; }
    void deselect() override { canvas->commitShapes(); }
    void cleared() override { moveTo = true; }

    void mousePressed(glm::vec2 p) override {
        mouseUp = false;
        canvas->commitShapes();
    }

    void mouseMoved(glm::vec2 p) override {
        if (!mouseUp) return;
        if (moveTo) {
            canvas->createShapes.push_back(canvas->makeShape(p));
            moveTo = false;
        } else if (canvas->hasCreateShapes()) {
            canvas->getCurrentCreateShape()->curveTo(p);
        }
    }

    void mouseReleased(glm::vec2 p) override { mouseUp = true; moveTo = true; }
};

//////////////////////////////////////////////////////////////
// SPLATTER SHAPES - ink splatter (based on Stamen Design's Splatter)
//////////////////////////////////////////////////////////////
class SplatterShapesModule : public AlcModule {
public:
    ofParameter<int> splatSize{"Size", 50, 1, 100};
    ofParameter<int> drips{"Drips", 10, 0, 50};

    glm::vec2 start, end;
    float newSizeInfluence = 1, midPointPush = 0.5f, maxLineWidth = 75, size = 1;

    SplatterShapesModule() {
        params.setName("Splatter Shapes");
        params.add(splatSize);
        params.add(drips);
        splatSize.addListener(this, &SplatterShapesModule::sizeChanged);
    }
    std::string getName() override { return "Splatter Shapes"; }

    void sizeChanged(int& v) {
        newSizeInfluence = ofMap(v, 1, 100, 0, 2);
        size = newSizeInfluence;
    }

    void setup() override {
        newSizeInfluence = ofMap(splatSize, 1, 100, 0, 2);
        midPointPush = 0.5f;
        maxLineWidth = ofRandom(50) + 50.0f;
        size = 1;
    }

    void mousePressed(glm::vec2 p) override { start = p; end = p; }

    void mouseDragged(glm::vec2 p) override {
        glm::vec2 mid = (end - start) * (1.0f + midPointPush) + start;
        start = end;
        end = p;
        float dist = glm::distance(start, end);
        if (dist == 0) dist = 1.0f;
        float newSize = maxLineWidth / dist;
        size = newSizeInfluence * newSize + (1.0f - newSizeInfluence) * size;
        splat(start, end, mid, size);
    }

    void mouseReleased(glm::vec2 p) override { canvas->commitShapes(); }

    void splat(glm::vec2 s, glm::vec2 e, glm::vec2 mid, float d) {
        if (d < 0) d = 0;
        auto firstShape = canvas->makeShape(s);
        firstShape->lineWidth = d;
        firstShape->quadTo(mid, e);
        canvas->createShapes.push_back(firstShape);

        float splotch = glm::distance(s, e);
        int quarterDrips = drips / 4;
        int n = quarterDrips + (int)ofRandom(0, drips);
        for (int i = 0; i < n; i++) {
            float x4 = splotch * (ofRandom(1) - 0.5f);
            float y4 = splotch * (ofRandom(1) - 0.5f);
            float x5 = ofRandom(1) - 0.5f;
            float y5 = ofRandom(1) - 0.5f;
            float dd = d * (0.5f + ofRandom(1));
            if (dd < 0) dd = 0;
            auto shape = canvas->makeShape({s.x + x4, s.y + y4});
            shape->lineWidth = dd;
            shape->curveTo({s.x + x4 + x5, s.y + y4 + y5});
            canvas->createShapes.push_back(shape);
        }
    }
};

//////////////////////////////////////////////////////////////
// RIBBON SHAPES - physics ribbon (based on James Alliban / Erik Natzke)
//////////////////////////////////////////////////////////////
class RibbonShapesModule : public AlcModule {
public:
    ofParameter<int> ribbonSize{"Size", 50, 1, 100};
    ofParameter<int> spacing{"Spacing", 25, 1, 100};
    ofParameter<int> frictionParam{"Friction", 110, 1, 200};
    ofParameter<int> gravityParam{"Gravity", 15, 0, 200};

    struct Particle {
        float px = 0, py = 0;
        float xSpeed = 0, ySpeed = 0;
        float leftPX = 0, leftPY = 0, rightPX = 0, rightPY = 0;
        float lcx2 = 0, lcy2 = 0, rcx2 = 0, rcy2 = 0;
        float radius = 0;
    };

    static constexpr int particleAmount = 20;
    float randomness = 0.2f;
    float radiusMax = 50, radiusDivide = 10;
    float gravity = 0.15f, friction = 1.10f;
    float maxDistance = 40, drag = 2.0f, dragFlare = 0.015f;

    std::vector<Particle> particles;
    int particlesAssigned = 0;
    uint64_t time = 0;

    RibbonShapesModule() {
        params.setName("Ribbon Shapes");
        params.add(ribbonSize);
        params.add(spacing);
        params.add(frictionParam);
        params.add(gravityParam);
    }
    std::string getName() override { return "Ribbon Shapes"; }

    void setup() override { initRibbon(); }
    void cleared() override { applyParams(); }

    void applyParams() {
        radiusMax = ribbonSize;
        radiusDivide = (100 - ribbonSize) / 5.0f;
        friction = frictionParam * 0.01f;
        gravity = gravityParam * 0.01f;
    }

    void initRibbon() {
        particles.assign(particleAmount, Particle());
        particlesAssigned = 0;
        applyParams();
    }

    void mousePressed(glm::vec2 p) override {
        canvas->createShapes.push_back(canvas->makeShape());
    }

    void mouseDragged(glm::vec2 p) override {
        applyParams();
        if (ofGetElapsedTimeMillis() - time >= (uint64_t)spacing.get()) {
            canvas->commitShapes();
            canvas->createShapes.push_back(canvas->makeShape());
            time = ofGetElapsedTimeMillis();
        } else {
            addParticle(p.x, p.y);
            drawCurve();
        }
    }

    void mouseReleased(glm::vec2 p) override {
        initRibbon();
        canvas->commitShapes();
    }

    void addParticle(float x, float y) {
        if (particlesAssigned == particleAmount) {
            for (int i = 1; i < particleAmount; i++) particles[i - 1] = particles[i];
            particles[particleAmount - 1] = Particle();
            particles[particleAmount - 1].px = x;
            particles[particleAmount - 1].py = y;
        } else {
            particles[particlesAssigned] = Particle();
            particles[particlesAssigned].px = x;
            particles[particlesAssigned].py = y;
            particlesAssigned++;
        }
    }

    void calculateParticle(int i) {
        Particle& p = particles[i];
        Particle& pm1 = particles[i - 1];
        Particle& pp1 = particles[i + 1];

        float cx1 = (pm1.px + p.px) / 2;
        float cy1 = (pm1.py + p.py) / 2;
        float cx2 = (pp1.px + p.px) / 2;
        float cy2 = (pp1.py + p.py) / 2;

        float dx = cx2 - cx1;
        float dy = cy2 - cy1;
        float pRadians = atan2f(dy, dx);
        float dist = sqrtf(dx * dx + dy * dy);

        if (dist > maxDistance) {
            float oldX = p.px, oldY = p.py;
            p.px += (maxDistance / drag) * cosf(pRadians);
            p.py += (maxDistance / drag) * sinf(pRadians);
            p.xSpeed += (p.px - oldX) * dragFlare;
            p.ySpeed += (p.py - oldY) * dragFlare;
        }

        p.ySpeed += gravity;
        p.xSpeed *= friction;
        p.ySpeed *= friction;
        p.px += p.xSpeed + ofRandom(0.3f);
        p.py += p.ySpeed + ofRandom(0.3f);

        float randX = ((randomness / 2) - ofRandom(randomness)) * dist;
        float randY = ((randomness / 2) - ofRandom(randomness)) * dist;
        p.px += randX;
        p.py += randY;

        if (i > particleAmount / 2) {
            p.radius = dist / radiusDivide;
        } else {
            p.radius = pp1.radius * 0.9f;
        }
        if (p.radius > radiusMax) p.radius = radiusMax;
        if (i == particleAmount - 2 || i == 1) {
            if (p.radius > 1) p.radius = 1;
        }

        float threeHalfPi = glm::half_pi<float>() * 3;
        float halfPi = glm::half_pi<float>();
        p.leftPX = p.px + cosf(pRadians + threeHalfPi) * p.radius;
        p.leftPY = p.py + sinf(pRadians + threeHalfPi) * p.radius;
        p.rightPX = p.px + cosf(pRadians + halfPi) * p.radius;
        p.rightPY = p.py + sinf(pRadians + halfPi) * p.radius;

        p.lcx2 = (pp1.leftPX + p.leftPX) / 2;
        p.lcy2 = (pp1.leftPY + p.leftPY) / 2;
        p.rcx2 = (pp1.rightPX + p.rightPX) / 2;
        p.rcy2 = (pp1.rightPY + p.rightPY) / 2;
    }

    void drawCurve() {
        for (int i = 1; i < particlesAssigned - 1; i++) calculateParticle(i);
        if (particlesAssigned <= 1) return;
        auto shape = canvas->getCurrentCreateShape();
        if (!shape) return;

        std::vector<AlcSeg> segs;
        Particle& p0 = particles[1];
        segs.push_back({AlcSeg::MOVE, {}, {}, {p0.lcx2, p0.lcy2}});

        for (int i = 2; i < particlesAssigned - 4; i++) {
            Particle& p = particles[i];
            segs.push_back({AlcSeg::CUBIC, {p.leftPX, p.leftPY}, {p.lcx2, p.lcy2}, {p.lcx2, p.lcy2}});
        }
        for (int i = particlesAssigned - 4; i > 1; i--) {
            Particle& p = particles[i];
            Particle& pm1 = particles[i - 1];
            segs.push_back({AlcSeg::CUBIC, {p.rightPX, p.rightPY}, {pm1.rcx2, pm1.rcy2}, {pm1.rcx2, pm1.rcy2}});
        }
        segs.push_back({AlcSeg::CLOSE, {}, {}, {}});

        shape->segs = segs;
        shape->totalPoints = (int)segs.size();
        shape->penShape = true;
        shape->markDirty();
    }
};

//////////////////////////////////////////////////////////////
// MIC SHAPES - line width / shake driven by microphone level
//////////////////////////////////////////////////////////////
class MicShapesModule : public AlcModule {
public:
    ofParameter<bool> shake{"Shake Mode", false};
    ofParameter<int> volume{"Volume", 50, 0, 100};
    glm::vec2 lastPt;
    bool hasLastPt = false;

    MicShapesModule() {
        params.setName("Mic Shapes");
        params.add(shake);
        params.add(volume);
    }
    std::string getName() override { return "Mic Shapes"; }

    void setup() override { AlcMicrophone::get().start(); }
    void reselect() override { AlcMicrophone::get().start(); }
    void deselect() override { AlcMicrophone::get().stop(); }
    void cleared() override { hasLastPt = false; }

    float getMicLevel() { return AlcMicrophone::get().getMicLevel() * 2.0f; }
    float volumeScale() { return volume * 0.02f; }

    void mousePressed(glm::vec2 p) override {
        std::shared_ptr<AlcShape> shape;
        if (shake) {
            shape = canvas->makeShape(p);
        } else {
            shape = canvas->makeShape();
            shape->spineTo(p, getMicLevel(), canvas->penLocationChanged);
        }
        canvas->createShapes.push_back(shape);
        lastPt = p;
        hasLastPt = true;
    }

    void mouseDragged(glm::vec2 p) override {
        auto currentShape = canvas->getCurrentCreateShape();
        if (!currentShape) return;
        float micLevel = getMicLevel();

        if (shake) {
            auto samples = AlcMicrophone::get().getSamples16();
            float first = samples.empty() ? 0 : samples[0] / 256.0f; // ~byte range
            double thisLevel = (first == 0) ? micLevel : first * micLevel;
            glm::vec2 pt = AlcShape::rightAngle(p, hasLastPt ? lastPt : p, (float)(thisLevel * volumeScale()));
            currentShape->curveTo(pt);
        } else {
            micLevel = micLevel * volumeScale();
            if (micLevel < 1) micLevel = 1;
            currentShape->spineTo(p, micLevel, canvas->penLocationChanged);
        }
        lastPt = p;
        hasLastPt = true;
    }

    void mouseReleased(glm::vec2 p) override {
        auto currentShape = canvas->getCurrentCreateShape();
        if (!currentShape) return;
        if (shake) currentShape->lineTo(p);
        canvas->commitShapes();
    }
};
