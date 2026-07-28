// Affect modules - C++/openFrameworks ports of org.alchemy.affect.*
// from the Alchemy project (http://al.chemy.org), GPL v3.
// Copyright (c) 2007-2010 Karl D.D. Willis (original Java)
#pragma once
#include "AlcModule.h"
#include "AlcMicrophone.h"

//////////////////////////////////////////////////////////////
// MIRROR - live reflected copies of the in-progress shape
//////////////////////////////////////////////////////////////
class MirrorAffect : public AlcModule {
public:
    ofParameter<bool> horizontal{"Horizontal", true};
    ofParameter<bool> vertical{"Vertical", false};
    ofParameter<float> axisX{"Axis X", 0.5f, 0.0f, 1.0f}; // fraction of canvas
    ofParameter<float> axisY{"Axis Y", 0.5f, 0.0f, 1.0f};

    MirrorAffect() {
        params.setName("Mirror");
        params.add(horizontal);
        params.add(vertical);
        params.add(axisX);
        params.add(axisY);
    }
    std::string getName() override { return "Mirror"; }

    int shapeCount() {
        int c = 0;
        if (horizontal) c++;
        if (vertical) c++;
        if (horizontal && vertical) c++;
        return c;
    }

    void placeShape(std::shared_ptr<AlcShape> s, int index) {
        if ((int)canvas->affectShapes.size() == index) {
            canvas->affectShapes.push_back(s);
        } else if (index < (int)canvas->affectShapes.size()) {
            canvas->affectShapes[index] = s;
        } else {
            canvas->affectShapes.push_back(s); // fall back to append
        }
    }

    std::shared_ptr<AlcShape> reflectedClone(std::shared_ptr<AlcShape> shape, bool flipH, bool flipV) {
        float hAxis = axisX * canvas->width;
        float vAxis = axisY * canvas->height;
        auto clone = shape->clone();
        if (clone->hasSpine()) {
            // Reflect the spine and rebuild the variable-width outline
            if (flipH) for (auto& p : clone->spine) p.x = hAxis * 2 - p.x;
            if (flipV) for (auto& p : clone->spine) p.y = vAxis * 2 - p.y;
            clone->createSpine();
            clone->applyCanvasStyle(shape->color, shape->alpha, shape->style, shape->lineWidth);
        } else {
            if (flipH) clone->reflectH(hAxis);
            if (flipV) clone->reflectV(vAxis);
        }
        return clone;
    }

    void affect() override {
        int count = shapeCount();
        if (count == 0) return;
        int numCreate = (int)canvas->createShapes.size();
        for (int i = 0; i < numCreate; i++) {
            auto shape = canvas->createShapes[i];
            int index = i * count;
            if (horizontal) {
                placeShape(reflectedClone(shape, true, false), index);
                index++;
            }
            if (vertical) {
                placeShape(reflectedClone(shape, false, true), index);
                index++;
            }
            if (horizontal && vertical) {
                placeShape(reflectedClone(shape, true, true), index);
            }
        }
    }
};

//////////////////////////////////////////////////////////////
// BLINDNESS - canvas is frozen while drawing
//////////////////////////////////////////////////////////////
class BlindnessAffect : public AlcModule {
public:
    ofParameter<bool> autoReveal{"Auto Reveal", true};

    BlindnessAffect() {
        params.setName("Blindness");
        params.add(autoReveal);
    }
    std::string getName() override { return "Blindness"; }

    void setup() override { canvas->redrawEnabled = false; }
    void reselect() override { canvas->redrawEnabled = false; }
    void deselect() override {
        canvas->redrawEnabled = true;
        canvas->forceRedraw();
    }

    void mouseReleased(glm::vec2 p) override {
        if (autoReveal) canvas->forceRedraw();
    }

    void keyReleased(int key) override {
        if (key == 'r') canvas->forceRedraw();
    }
};

//////////////////////////////////////////////////////////////
// DISPLACE - shifts in-progress shape points as they are drawn
//////////////////////////////////////////////////////////////
class DisplaceAffect : public AlcModule {
public:
    ofParameter<int> displacement{"Displacement", 7, 1, 15};
    glm::vec2 oldP;
    float speed = 0;
    bool mouseDown = false;

    DisplaceAffect() {
        params.setName("Displace");
        params.add(displacement);
    }
    std::string getName() override { return "Displace"; }

    void mousePressed(glm::vec2 p) override { mouseDown = true; oldP = p; }
    void mouseDragged(glm::vec2 p) override {
        speed = displacement - (fabsf(p.x - oldP.x) + fabsf(p.y - oldP.y));
        oldP = p;
    }
    void mouseReleased(glm::vec2 p) override { mouseDown = false; }

    glm::vec2 displaced(glm::vec2 pt, glm::vec2 lastPt) {
        float angle = atan2f(pt.y - lastPt.y, pt.x - lastPt.x);
        return {pt.x + speed * cosf(angle), pt.y + speed * sinf(angle)};
    }

    void affect() override {
        if (!mouseDown) return;
        for (auto& shape : canvas->createShapes) {
            glm::vec2 lastPt = shape->currentPoint();
            if (shape->hasSpine()) {
                if (shape->spine.size() > 1) {
                    for (auto& p : shape->spine) p = displaced(p, lastPt);
                    shape->createSpine();
                }
            } else {
                for (auto& seg : shape->segs) {
                    if (seg.type == AlcSeg::CLOSE) continue;
                    if (seg.type == AlcSeg::QUAD) seg.c1 = displaced(seg.c1, lastPt);
                    if (seg.type == AlcSeg::CUBIC) {
                        seg.c1 = displaced(seg.c1, lastPt);
                        seg.c2 = displaced(seg.c2, lastPt);
                    }
                    seg.p = displaced(seg.p, lastPt);
                }
                shape->markDirty();
            }
        }
    }
};

//////////////////////////////////////////////////////////////
// RANDOM - hovering distorts committed shapes near the cursor
//////////////////////////////////////////////////////////////
class RandomAffect : public AlcModule {
public:
    ofParameter<int> distortion{"Distortion", 50, 1, 100};
    bool mouseDown = false;
    static constexpr int proximity = 5;

    RandomAffect() {
        params.setName("Random");
        params.add(distortion);
    }
    std::string getName() override { return "Random"; }

    void mousePressed(glm::vec2 p) override { mouseDown = true; }
    void mouseReleased(glm::vec2 p) override { mouseDown = false; }

    float mess(float f) {
        float topEnd = distortion * 0.15f;
        return f + ofRandom(-topEnd, topEnd);
    }

    bool closeBy(glm::vec2 a, glm::vec2 b) {
        return fabsf(a.x - b.x) < proximity || fabsf(a.y - b.y) < proximity;
    }

    void mouseMoved(glm::vec2 pt) override {
        if (mouseDown) return;
        // Newest shape under the cursor
        for (int i = (int)canvas->shapes.size() - 1; i >= 0; i--) {
            auto& shape = canvas->shapes[i];
            if (!shape->contains(pt)) continue;
            for (auto& seg : shape->segs) {
                if (seg.type == AlcSeg::CLOSE || seg.type == AlcSeg::MOVE) continue;
                if (closeBy(pt, seg.p)) {
                    if (seg.type == AlcSeg::QUAD) seg.c1 = {mess(seg.c1.x), mess(seg.c1.y)};
                    if (seg.type == AlcSeg::CUBIC) {
                        seg.c1 = {mess(seg.c1.x), mess(seg.c1.y)};
                        seg.c2 = {mess(seg.c2.x), mess(seg.c2.y)};
                    }
                    seg.p = {mess(seg.p.x), mess(seg.p.y)};
                }
            }
            shape->markDirty();
            canvas->forceRedraw();
            break;
        }
    }
};

//////////////////////////////////////////////////////////////
// SMOOTH - hovering smooths committed shapes
//////////////////////////////////////////////////////////////
class SmoothAffect : public AlcModule {
public:
    ofParameter<bool> repeat{"Repeat", false};
    uint64_t time = 0;
    static constexpr uint64_t spacing = 75;

    SmoothAffect() {
        params.setName("Smooth");
        params.add(repeat);
    }
    std::string getName() override { return "Smooth"; }

    void mouseMoved(glm::vec2 pt) override {
        if (canvas->penDown) return;
        if (ofGetElapsedTimeMillis() - time < spacing) return;
        time = ofGetElapsedTimeMillis();

        for (int i = (int)canvas->shapes.size() - 1; i >= 0; i--) {
            auto& shape = canvas->shapes[i];
            if (!shape->contains(pt)) continue;
            auto points = shape->getPoints();
            if (points.size() < 3) break;

            std::vector<AlcSeg> segs;
            for (size_t j = 0; j < points.size(); j++) {
                if (j == 0) {
                    segs.push_back({AlcSeg::MOVE, {}, {}, points[j]});
                } else if (j == points.size() - 1) {
                    segs.push_back({AlcSeg::LINE, {}, {}, points[j]});
                } else {
                    glm::vec2 p0 = points[j - 1];
                    glm::vec2 p1 = points[j];
                    glm::vec2 p2 = points[j + 1];
                    glm::vec2 avg = p0 * 0.25f + p1 * 0.5f + p2 * 0.25f;
                    glm::vec2 pt2 = (p0 + avg) * 0.5f;
                    segs.push_back({AlcSeg::QUAD, p0, {}, pt2});
                }
            }

            if (repeat) {
                auto copy = canvas->makeShape();
                copy->segs = segs;
                copy->totalPoints = (int)segs.size();
                copy->markDirty();
                canvas->shapes.push_back(copy);
            } else {
                shape->segs = segs;
                shape->markDirty();
            }
            canvas->forceRedraw();
            break;
        }
    }
};

//////////////////////////////////////////////////////////////
// GRADIENT - fades shapes from their color to transparent
//////////////////////////////////////////////////////////////
class GradientAffect : public AlcModule {
public:
    GradientAffect() { params.setName("Gradient"); }
    std::string getName() override { return "Gradient"; }

    void setGradient(std::shared_ptr<AlcShape> shape) {
        glm::vec2 p1, p2;
        bool found = false;

        if (shape->penShape) {
            if (shape->hasSpine()) {
                if (!shape->spine.empty()) {
                    p1 = shape->spine[0];
                    p2 = shape->spine[shape->spine.size() / 2];
                    found = true;
                }
            } else {
                for (const auto& seg : shape->segs) {
                    if (seg.type == AlcSeg::MOVE) { p1 = seg.p; found = true; break; }
                }
                if (found) p2 = shape->currentPoint();
            }
        } else if (!shape->hasGradient) {
            ofRectangle b = shape->getBounds();
            p1 = {ofRandom(b.x, b.x + b.width), ofRandom(b.y, b.y + b.height)};
            p2 = {ofRandom(b.x, b.x + b.width), ofRandom(b.y, b.y + b.height)};
            found = true;
        }

        if (found) {
            shape->hasGradient = true;
            shape->gradP1 = p1;
            shape->gradP2 = p2;
            shape->gradC1 = shape->color;
            shape->gradC1.a = shape->alpha;
            shape->gradC2 = shape->color;
            shape->gradC2.a = 0;
        }
    }

    void affect() override {
        for (auto& s : canvas->createShapes) setGradient(s);
        for (auto& s : canvas->affectShapes) setGradient(s);
    }
};

//////////////////////////////////////////////////////////////
// COLOR SWITCHER - randomizes the canvas color per shape
//////////////////////////////////////////////////////////////
class ColorSwitcherAffect : public AlcModule {
public:
    ofParameter<bool> switchColor{"Switch Color", true};
    ofParameter<bool> switchAlpha{"Switch Alpha", true};
    ofParameter<bool> constantColor{"Constant", false};
    ofParameter<bool> useBaseColor{"Use Base Color", true};
    ofParameter<int> range{"Range", 50, 0, 100};

    ofColor baseColor;
    uint64_t mouseDelayTime = 0;
    static constexpr uint64_t mouseDelayGap = 50;

    ColorSwitcherAffect() {
        params.setName("Color Switcher");
        params.add(switchColor);
        params.add(switchAlpha);
        params.add(constantColor);
        params.add(useBaseColor);
        params.add(range);
    }
    std::string getName() override { return "Color Switcher"; }

    void setup() override { baseColor = canvas->color; }
    void reselect() override { baseColor = canvas->color; }

    float diverge(float num, float halfRange) {
        float mn = num - halfRange, mx = num + halfRange;
        if (mn < 0) { mx += -mn; mn = 0; }
        else if (mx > 1) { mn -= (mx - 1); mx = 1; }
        return ofRandom(mn, mx);
    }

    void applyNewColor() {
        if (switchColor) {
            ofColor c;
            if (useBaseColor) {
                float halfRange = (range / 100.0f) / 2.0f;
                float h = diverge(baseColor.getHue() / 255.0f, halfRange);
                float s = diverge(baseColor.getSaturation() / 255.0f, halfRange);
                float b = diverge(baseColor.getBrightness() / 255.0f, halfRange);
                c.setHsb(h * 255, s * 255, b * 255);
            } else {
                c = ofColor(ofRandom(255), ofRandom(255), ofRandom(255));
            }
            canvas->color = c;
        }
        if (switchAlpha) canvas->alpha = (int)ofRandom(0, 255);
        if (!switchColor && !switchAlpha) return;

        for (auto& s : canvas->createShapes) {
            s->color = canvas->color;
            s->alpha = canvas->alpha;
            s->markDirty();
        }
        for (auto& s : canvas->affectShapes) {
            s->color = canvas->color;
            s->alpha = canvas->alpha;
            s->markDirty();
        }
    }

    void mousePressed(glm::vec2 p) override {
        mouseDelayTime = ofGetElapsedTimeMillis();
        applyNewColor();
    }

    void mouseDragged(glm::vec2 p) override {
        if (!constantColor) return;
        if (ofGetElapsedTimeMillis() - mouseDelayTime >= mouseDelayGap) {
            mouseDelayTime = ofGetElapsedTimeMillis();
            applyNewColor();
        }
    }
};

//////////////////////////////////////////////////////////////
// REPEAT - hovering repeats the shape under the cursor
//////////////////////////////////////////////////////////////
class RepeatAffect : public AlcModule {
public:
    ofParameter<bool> repeat{"Repeat", true};
    ofParameter<int> interval{"Interval", 50, 0, 100};

    uint64_t mouseDelayTime = 0;
    bool mouseFirstRun = true;
    bool mouseDown = false;
    bool haveShapeSize = false;
    glm::vec2 shapeSize, shapeOffset;
    int outside = 0;
    bool update_ = false;
    static constexpr int margin = 10;

    RepeatAffect() {
        params.setName("Repeat");
        params.add(repeat);
        params.add(interval);
    }
    std::string getName() override { return "Repeat"; }

    uint64_t gap() { return (uint64_t)(interval * 2 + 50); }

    bool similarSize(glm::vec2 newSize) {
        float diff = fabsf(newSize.x - shapeSize.x) + fabsf(newSize.y - shapeSize.y);
        return diff <= 10;
    }

    void repeatShape(glm::vec2 pt, int activeShape) {
        auto original = canvas->shapes[activeShape];
        auto shape = original->clone();
        ofRectangle bounds = shape->getBounds();

        if (!haveShapeSize || !similarSize({bounds.width, bounds.height}) || update_) {
            shapeSize = {bounds.width, bounds.height};
            shapeOffset = {pt.x - bounds.x, pt.y - bounds.y};
            haveShapeSize = true;
            update_ = false;
        }

        glm::vec2 offset(pt.x - (bounds.x + shapeOffset.x), pt.y - (bounds.y + shapeOffset.y));
        shape->move(offset.x, offset.y);
        canvas->affectShapes.push_back(shape);
    }

    void mouseInside(glm::vec2 p) {
        int currentActiveShape = -1;
        for (int i = (int)canvas->shapes.size() - 1; i >= 0; i--) {
            ofRectangle bounds = canvas->shapes[i]->getBounds();
            if (outside == 0) {
                bounds.x -= margin; bounds.y -= margin;
                bounds.width += margin * 2; bounds.height += margin * 2;
            }
            if (bounds.inside(p.x, p.y)) {
                currentActiveShape = i;
                break;
            }
        }
        if (currentActiveShape >= 0) {
            outside = 0;
            if (repeat) repeatShape(p, currentActiveShape);
        } else {
            outside++;
            if (outside == 3) {
                canvas->commitShapes();
                update_ = true;
            }
        }
    }

    void mousePressed(glm::vec2 p) override {
        mouseDown = true;
        if (outside <= 2) {
            canvas->commitAffectShapes();
            update_ = true;
        }
    }

    void mouseReleased(glm::vec2 p) override { mouseDown = false; }

    void mouseMoved(glm::vec2 p) override {
        if (mouseDown) return;
        if (mouseFirstRun) {
            mouseDelayTime = ofGetElapsedTimeMillis();
            mouseInside(p);
            mouseFirstRun = false;
        } else if (ofGetElapsedTimeMillis() - mouseDelayTime >= gap()) {
            mouseDelayTime = ofGetElapsedTimeMillis();
            mouseInside(p);
        }
    }

    void keyPressed(int key) override {
        if (key == 'b') repeat = !repeat;
    }
};

//////////////////////////////////////////////////////////////
// LIMIT - caps the number of shapes, culling the oldest
//////////////////////////////////////////////////////////////
class LimitAffect : public AlcModule {
public:
    ofParameter<int> limit{"Shape Limit", 10, 1, 100};

    LimitAffect() {
        params.setName("Limit");
        params.add(limit);
    }
    std::string getName() override { return "Limit"; }

    void affect() override {
        int total = (int)(canvas->shapes.size() + canvas->createShapes.size() + canvas->affectShapes.size());
        bool removed = false;
        while (total > limit && !canvas->shapes.empty()) {
            canvas->shapes.erase(canvas->shapes.begin());
            total--;
            removed = true;
        }
        if (removed) canvas->forceRedraw();
    }
};

//////////////////////////////////////////////////////////////
// MIC EXPAND - click a shape, sound inflates/distorts it
//////////////////////////////////////////////////////////////
class MicExpandAffect : public AlcModule {
public:
    ofParameter<bool> wave{"Wave Mode", true};
    ofParameter<int> volume{"Volume", 50, 0, 100};

    int activeShape = -1;
    uint64_t delayTime = 0;
    static constexpr uint64_t delayGap = 50;

    MicExpandAffect() {
        params.setName("Mic Expand");
        params.add(wave);
        params.add(volume);
    }
    std::string getName() override { return "Mic Expand"; }

    void setup() override { AlcMicrophone::get().start(); }
    void reselect() override { AlcMicrophone::get().start(); }
    void deselect() override {
        AlcMicrophone::get().stop();
        activeShape = -1;
    }

    void mousePressed(glm::vec2 p) override {
        activeShape = -1;
        for (int i = (int)canvas->shapes.size() - 1; i >= 0; i--) {
            if (canvas->shapes[i]->contains(p) || canvas->shapes[i]->getBounds().inside(p.x, p.y)) {
                activeShape = i;
                break;
            }
        }
    }

    void mouseReleased(glm::vec2 p) override { activeShape = -1; }

    void update() override {
        if (activeShape < 0 || activeShape >= (int)canvas->shapes.size()) return;
        if (ofGetElapsedTimeMillis() - delayTime < delayGap) return;
        delayTime = ofGetElapsedTimeMillis();

        auto shape = canvas->shapes[activeShape];
        ofRectangle rect = shape->getBounds();

        // If the shape has grown beyond the window, remove it
        if (rect.x <= 0 && rect.y <= 0 &&
            rect.x + rect.width >= canvas->width && rect.y + rect.height >= canvas->height) {
            canvas->shapes.erase(canvas->shapes.begin() + activeShape);
            activeShape = -1;
            canvas->forceRedraw();
            return;
        }

        if (wave) {
            float waveVolume = volume * 0.0003f;
            auto samples = AlcMicrophone::get().getSamples16();
            if (samples.empty()) return;
            glm::vec2 centre(rect.x + rect.width / 2, rect.y + rect.height / 2);
            size_t k = 0;
            for (auto& seg : shape->segs) {
                if (seg.type == AlcSeg::CLOSE) continue;
                float sample = samples[k % samples.size()] * waveVolume;
                glm::vec2 dir = seg.p - centre;
                float len = glm::length(dir);
                if (len > 0.001f) dir /= len; else dir = {1, 0};
                seg.p += dir * sample;
                k++;
            }
            shape->markDirty();
        } else {
            float levelVolume = volume * 0.001f;
            double adjustedLevel = 0.9 + AlcMicrophone::get().getMicLevel() * levelVolume;
            glm::vec2 centre(rect.x + rect.width / 2, rect.y + rect.height / 2);
            shape->scaleAbout((float)adjustedLevel, centre);
        }
        canvas->forceRedraw();
    }
};
