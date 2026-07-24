#pragma once
#include "ofMain.h"

class Brush {
public:
    virtual ~Brush() {}
    virtual void setup() = 0;
    virtual void update() = 0;
    virtual void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) = 0;
    virtual string getName() = 0;
};

// Plain hard-edged circle dab. Deliberately NOT textured/anti-aliased: the
// original Alchemy is Java2D with no smoothing hint, so its shapes rasterize
// with a raw, jagged pixel edge rather than a soft/blurred one. Matching that
// look means staying on immediate-mode polygon fill (with no ofEnableSmoothing
// active anywhere in the draw path), not a soft gradient texture.
inline void drawStamp(ofPoint p, float radius, ofColor color) {
    ofSetColor(color);
    ofDrawCircle(p, radius);
}

// Draws a chain of dabs between two points spaced ~ every `spacing` pixels so
// fast drags stay covered instead of showing gaps between the single
// start/end stamps a naive brush would leave - same hard-edged ofDrawCircle,
// just sampled along the segment.
inline void drawStampedLine(ofPoint from, ofPoint to, float radius, ofColor color, float spacing) {
    float dist = ofDist(from.x, from.y, to.x, to.y);
    int steps = std::max(1, (int)(dist / std::max(1.0f, spacing)));
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / steps;
        ofPoint p = from * (1.0f - t) + to * t;
        drawStamp(p, radius, color);
    }
}

class SplatterBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        for(int i=0; i<40; i++) {
            float randomSize = ofRandom(0.5, 2.0);
            if (ofRandom(0, 1) < 0.1) {
                randomSize = ofRandom(5.0, 15.0);
            } else if (ofRandom(0, 1) < 0.1) {
                randomSize = ofRandom(0.1, 0.5);
            }
            float offsetX = (spatterSize > 0) ? ofRandom(-spatterSize, spatterSize) : 0;
            float offsetY = (spatterSize > 0) ? ofRandom(-spatterSize, spatterSize) : 0;
            drawStamp(ofPoint(current_p.x + offsetX, current_p.y + offsetY), randomSize * brushSensitivity, color);
        }
    }
    string getName() override { return "Splatter"; }
};

class TraceBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        if (prev_p.x != 0 || prev_p.y != 0) {
            drawStampedLine(prev_p, current_p, brushSensitivity / 2.0f, color, brushSensitivity * 0.4f);
        } else {
            drawStamp(current_p, brushSensitivity, color);
        }
    }
    string getName() override { return "Trace"; }
};

class PressureBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        float size = ofMap(speed, 0, 100, 1, 20, true) * brushSensitivity;
        drawStamp(current_p, size, color);
    }
    string getName() override { return "Pressure"; }
};

class SpeedBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        float brightness = ofMap(speed, 0, 50, 50, 255, true);
        ofColor newColor = color;
        newColor.setBrightness(brightness);
        drawStamp(current_p, 3.0f * brushSensitivity, newColor);
    }
    string getName() override { return "Speed"; }
};

class CalligraphicBrush : public Brush {
    float penAngle = 45.0;
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        if (prev_p.x != 0 || prev_p.y != 0) {
            float angle = atan2(current_p.y - prev_p.y, current_p.x - prev_p.x);
            float angleDiff = ofRadToDeg(angle) - penAngle;
            float thickness = abs(cos(ofDegToRad(angleDiff))) * brushSensitivity + 1;
            ofSetColor(color);
            ofSetLineWidth(thickness);
            ofDrawLine(prev_p, current_p);
            drawStampedLine(prev_p, current_p, thickness / 2.0f, color, thickness * 0.5f);
        } else {
            drawStamp(current_p, 2.0f * brushSensitivity, color);
        }
    }
    string getName() override { return "Calligraphy"; }
};

struct DripParticle {
    ofPoint position;
    ofVec2f velocity;
    ofColor color;
    float lifetime;
    float maxLifetime;
    float size;
};

class DripBrush : public Brush {
    vector<DripParticle> drips;
    float gravity = 0.1;
public:
    void setup() override { drips.clear(); }
    void update() override {
        for (auto it = drips.begin(); it != drips.end(); ) {
            it->velocity.y += gravity;
            it->position += it->velocity;
            it->lifetime--;
            if (it->lifetime <= 0) it = drips.erase(it);
            else ++it;
        }
    }
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        drawStampedLine(prev_p, current_p, brushSensitivity / 2.0f, color, brushSensitivity * 0.5f);

        int numDrips = ofRandom(1, 5);
        for (int i = 0; i < numDrips; ++i) {
            DripParticle newDrip;
            newDrip.position = current_p + ofPoint(ofRandom(-5, 5), ofRandom(-5, 5));
            newDrip.velocity = ofVec2f(ofRandom(-0.5, 0.5), ofRandom(0.1, 0.5));
            newDrip.color = color;
            newDrip.color.a = 200;
            newDrip.maxLifetime = ofRandom(50, 150);
            newDrip.lifetime = newDrip.maxLifetime;
            newDrip.size = ofRandom(1, 3) * brushSensitivity;
            drips.push_back(newDrip);
        }

        for (const auto& drip : drips) {
            ofColor c = drip.color;
            c.a = (unsigned char)ofMap(drip.lifetime, 0, drip.maxLifetime, 0, drip.color.a);
            drawStamp(drip.position, drip.size, c);
        }
    }
    string getName() override { return "Drip"; }
};

class SquareBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        ofSetColor(color);

        float size = 10.0f * brushSensitivity;
        ofPushMatrix();
        ofTranslate(current_p);

        if (prev_p.x != 0 || prev_p.y != 0) {
            float angle = atan2(current_p.y - prev_p.y, current_p.x - prev_p.x);
            ofRotateRad(angle);
        }

        ofDrawRectangle(-size/2, -size/2, size, size);
        ofPopMatrix();
    }
    string getName() override { return "Square"; }
};

// --- Ribbon --------------------------------------------------------------
// A faithful re-implementation of Alchemy's "Ribbon" create-shape module.
// Decompiling org.alchemy.create.ribbonShapes wasn't possible here (no JVM
// to run javap/a decompiler), but the retained identifiers in its .class
// files (RibbonParticle, spine, leftPX/rightPX, lcx2/rcx2 Bezier controls,
// friction/gravity/drag, radiusMax/radiusDivide, maxDistance) describe the
// design clearly enough to rebuild it: each ribbon is a chain of physics
// particles (Verlet-integrated, gravity + friction + drag, chain-length
// constraint) with radius tapering along the chain, extruded left/right of
// its direction of travel and filled as a strip. Ribbons keep animating
// after the stroke (drooping/settling under gravity) and only get baked
// into the persistent canvas once they come to rest - mirroring the
// original's live-shape-then-commit behavior.
struct RibbonParticle {
    ofVec2f pos, oldPos;
    float radius;
};

struct RibbonStrand {
    vector<RibbonParticle> particles;
    ofColor color;
    ofBlendMode blendMode = OF_BLENDMODE_ALPHA;
    int age = 0;
};

class RibbonBrush : public Brush {
public:
    void setup() override { distanceSinceSpawn = 0; }

    void setCanvas(ofFbo* c) { canvasPtr = c; }

    void update() override {
        for (auto& s : strands) stepPhysics(s);

        for (auto it = strands.begin(); it != strands.end(); ) {
            if (isSettled(*it)) {
                bakeStrand(*it);
                it = strands.erase(it);
            } else {
                ++it;
            }
        }
    }

    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        ofVec2f cur(current_p.x, current_p.y);
        ofVec2f prev(prev_p.x, prev_p.y);
        distanceSinceSpawn += cur.distance(prev);

        float spacing = ofClamp(brushSensitivity * 1.5f, 6.0f, 40.0f);
        if (distanceSinceSpawn < spacing) return;
        distanceSinceSpawn = 0;

        ofVec2f dir = cur - prev;
        if (dir.length() < 0.001f) dir.set(1, 0);
        dir.normalize();
        ofVec2f perp(-dir.y, dir.x);

        int strandCount = (int)ofClamp(1 + spatterSize / 12.0f, 1.0f, 6.0f);
        const int particlesPerStrand = 14;
        const float segmentLength = 4.0f;

        for (int i = 0; i < strandCount; i++) {
            RibbonStrand s;
            s.color = color;
            s.blendMode = blendMode;

            float jitter = ofRandom(-8.0f, 8.0f);
            ofVec2f base = cur + perp * jitter;

            for (int j = 0; j < particlesPerStrand; j++) {
                RibbonParticle p;
                p.pos = base - dir * (j * segmentLength);
                p.oldPos = p.pos;
                float taper = ofMap((float)j, 0, particlesPerStrand - 1, 1.0f, 0.15f);
                p.radius = brushSensitivity * 2.0f * taper;
                s.particles.push_back(p);
            }
            strands.push_back(s);
        }
    }

    // Drawn every frame on top of the persisted canvas while a strand is
    // still animating; once settled it gets baked in and stops appearing here.
    void drawOverlay(ofFbo& renderTarget) {
        if (strands.empty()) return;
        renderTarget.begin();
        for (auto& s : strands) drawStrand(s);
        renderTarget.end();
    }

    string getName() override { return "Ribbon"; }

private:
    vector<RibbonStrand> strands;
    ofFbo* canvasPtr = nullptr;
    float distanceSinceSpawn = 0.0f;
    static constexpr float gravity = 0.25f;
    static constexpr float friction = 0.94f;
    static constexpr float restLength = 4.0f;
    static constexpr int maxAge = 240; // ~4s @60fps safety valve so numerical noise can't stall a strand forever

    void stepPhysics(RibbonStrand& s) {
        s.age++;
        for (auto& p : s.particles) {
            ofVec2f vel = (p.pos - p.oldPos) * friction;
            p.oldPos = p.pos;
            p.pos += vel;
            p.pos.y += gravity;
        }
        // Chain-length constraint (keeps neighboring particles ~restLength
        // apart, like a rope) relaxed over a few iterations for stability.
        for (int iter = 0; iter < 3; iter++) {
            for (size_t i = 1; i < s.particles.size(); i++) {
                RibbonParticle& a = s.particles[i - 1];
                RibbonParticle& b = s.particles[i];
                ofVec2f delta = b.pos - a.pos;
                float dist = delta.length();
                if (dist < 0.0001f) continue;
                float diff = (dist - restLength) / dist;
                ofVec2f correction = delta * diff * 0.5f;
                if (i > 1) a.pos += correction; // leave the head free to be re-anchored by new spawns
                b.pos -= correction;
            }
        }
    }

    bool isSettled(RibbonStrand& s) {
        if (s.age > maxAge) return true;
        float maxVel = 0.0f;
        for (auto& p : s.particles) maxVel = std::max(maxVel, (p.pos - p.oldPos).length());
        return maxVel < 0.05f;
    }

    void drawStrand(RibbonStrand& s) {
        if (s.particles.size() < 2) return;
        ofMesh mesh;
        mesh.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);

        size_t n = s.particles.size();
        for (size_t i = 0; i < n; i++) {
            ofVec2f dir;
            if (i == 0) dir = s.particles[1].pos - s.particles[0].pos;
            else if (i == n - 1) dir = s.particles[i].pos - s.particles[i - 1].pos;
            else dir = s.particles[i + 1].pos - s.particles[i - 1].pos;
            if (dir.length() < 0.0001f) dir.set(1, 0);
            dir.normalize();
            ofVec2f perp(-dir.y, dir.x);

            ofVec2f left = s.particles[i].pos + perp * s.particles[i].radius;
            ofVec2f right = s.particles[i].pos - perp * s.particles[i].radius;

            ofFloatColor col = s.color;
            col.a *= ofMap((float)i, 0, (float)(n - 1), 1.0f, 0.15f); // fade toward the tail

            mesh.addVertex(glm::vec3(left.x, left.y, 0));
            mesh.addColor(col);
            mesh.addVertex(glm::vec3(right.x, right.y, 0));
            mesh.addColor(col);
        }

        ofEnableBlendMode(s.blendMode);
        mesh.draw();
        ofDisableBlendMode();
    }

    void bakeStrand(RibbonStrand& s) {
        if (!canvasPtr) return;
        canvasPtr->begin();
        drawStrand(s);
        canvasPtr->end();
    }
};
