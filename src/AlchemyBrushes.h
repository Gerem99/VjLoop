#pragma once
#include "ofMain.h"

class Brush {
public:
    virtual ~Brush() {}
    virtual void setup() = 0;
    virtual void clear() {} // New method to completely clear brush state
    virtual void updateSettings(ofColor color, float brushSensitivity, ofBlendMode blendMode) {} // Captures UI state on click
    virtual void update() = 0;
    virtual void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) = 0;
    virtual string getName() = 0;
    virtual void mouseReleased(ofPoint p = ofPoint()) {} // Passed the release point for mirroring effects
};

// Plain hard-edged circle dab. Deliberately NOT textured/anti-aliased: matching
// classic Alchemy's raw, immediate-mode polygon style.
inline void drawStamp(ofPoint p, float radius, ofColor color) {
    ofSetColor(color);
    ofDrawCircle(p, std::max(0.5f, radius));
}

// Draws a chain of dabs between two points spaced every `spacing` pixels
// so fast drags stay covered without gaps.
inline void drawStampedLine(ofPoint from, ofPoint to, float radius, ofColor color, float spacing) {
    float dist = ofDist(from.x, from.y, to.x, to.y);
    float stepDist = std::max(1.0f, spacing);
    int steps = std::max(1, (int)(dist / stepDist));
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        ofPoint p = from * (1.0f - t) + to * t;
        drawStamp(p, radius, color);
    }
}

// ============================================================================
// 1. Splatter Brush: Organic radial ink splatter & aerosol spray
// ============================================================================
class SplatterBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        // Core stroke line so rapid swipes stay connected
        float coreR = std::max(1.0f, brushSensitivity * 1.5f);
        drawStampedLine(prev_p, current_p, coreR, color, coreR * 0.5f);

        // Radial spray along the segment
        float dist = ofDist(prev_p.x, prev_p.y, current_p.x, current_p.y);
        ofVec2f dir(current_p.x - prev_p.x, current_p.y - prev_p.y);
        float dirLen = dir.length();
        if (dirLen > 0.001f) dir /= dirLen;
        else dir.set(1.0f, 0.0f);

        float maxRadius = std::max(4.0f, spatterSize * (1.0f + brushSensitivity * 0.5f));
        int dropletCount = (int)ofClamp(12.0f + spatterSize * 0.5f, 10.0f, 32.0f);

        for (int i = 0; i < dropletCount; i++) {
            float t = ofRandom(0.0f, 1.0f);
            ofPoint basePt = prev_p * (1.0f - t) + current_p * t;

            // Power-law polar distribution: dense core, organic falloff
            float r = maxRadius * powf(ofRandom(0.0f, 1.0f), 1.6f);
            float angle = ofRandom(TWO_PI);
            ofPoint offset(cos(angle) * r, sin(angle) * r);

            // Forward inertia bias if moving quickly
            if (speed > 4.0f) {
                offset += dir * ofRandom(0.0f, std::min(speed * 0.4f, maxRadius * 0.6f));
            }

            // Natural particle size distribution: fine mist + occasional fat drops
            float rVal = ofRandom(1.0f);
            float dotSize;
            ofColor c = color;

            if (rVal < 0.70f) {
                // Fine mist
                dotSize = ofRandom(0.5f, 1.8f) * brushSensitivity;
                c.a = (unsigned char)(color.a * ofRandom(0.6f, 0.95f));
            } else if (rVal < 0.92f) {
                // Medium ink fleck
                dotSize = ofRandom(1.8f, 3.8f) * brushSensitivity;
            } else {
                // Bold splash droplet
                dotSize = ofRandom(4.0f, 8.5f) * brushSensitivity;
            }

            drawStamp(basePt + offset, dotSize, c);
        }
    }
    string getName() override { return "Splatter"; }
};

// ============================================================================
// 2. Trace Brush: Solid, responsive, clean ink contour
// ============================================================================
class TraceBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        float r = std::max(1.0f, brushSensitivity * 2.5f);
        if (prev_p.x != 0 || prev_p.y != 0) {
            drawStampedLine(prev_p, current_p, r, color, r * 0.35f);
        } else {
            drawStamp(current_p, r, color);
        }
    }
    string getName() override { return "Trace"; }
};

// ============================================================================
// 3. Pressure Brush: Smooth velocity-sensitive tapered digital ink pen
// ============================================================================
class PressureBrush : public Brush {
    float currentRadius = -1.0f;
public:
    void setup() override { currentRadius = -1.0f; }
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        // Moving slow presses down (thick ink pool); moving fast tapers to a needle point
        float targetRadius = ofMap(speed, 0.0f, 50.0f, brushSensitivity * 8.0f, brushSensitivity * 1.2f, true);
        if (currentRadius < 0.0f) currentRadius = targetRadius;

        float dist = ofDist(prev_p.x, prev_p.y, current_p.x, current_p.y);
        float stepDist = std::max(1.0f, std::min(currentRadius, targetRadius) * 0.35f);
        int steps = std::max(1, (int)(dist / stepDist));

        for (int i = 0; i <= steps; i++) {
            float t = (float)i / (float)steps;
            ofPoint p = prev_p * (1.0f - t) + current_p * t;
            float r = currentRadius * (1.0f - t) + targetRadius * t;
            drawStamp(p, r, color);
        }
        currentRadius = targetRadius;
    }
    string getName() override { return "Pressure"; }
};

// ============================================================================
// 4. Speed Brush: High-energy luminous speed streaks
// ============================================================================
class SpeedBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        ofVec2f dir(current_p.x - prev_p.x, current_p.y - prev_p.y);
        float len = dir.length();
        if (len > 0.001f) dir /= len;
        else dir.set(1.0f, 0.0f);
        ofVec2f perp(-dir.y, dir.x);

        // Speed increases luminosity/brightness
        float boost = ofMap(speed, 0.0f, 40.0f, 1.0f, 1.5f, true);
        ofColor c = color;
        c.r = (unsigned char)std::min(255.0f, c.r * boost);
        c.g = (unsigned char)std::min(255.0f, c.g * boost);
        c.b = (unsigned char)std::min(255.0f, c.b * boost);

        float mainRadius = std::max(1.0f, brushSensitivity * 2.2f);
        drawStampedLine(prev_p, current_p, mainRadius, c, mainRadius * 0.35f);

        // Rapid swipes emit secondary parallel energy streamers
        if (speed > 6.0f) {
            int streamers = (int)ofMap(speed, 6.0f, 60.0f, 2, 6, true);
            float spread = std::max(4.0f, brushSensitivity * 5.0f);
            for (int s = 0; s < streamers; s++) {
                float offset = ofRandom(-spread, spread);
                ofPoint p0 = prev_p + perp * offset;
                ofPoint p1 = current_p + perp * (offset + ofRandom(-3.0f, 3.0f));
                ofColor streamCol = c;
                streamCol.a = (unsigned char)(color.a * ofRandom(0.35f, 0.75f));
                drawStampedLine(p0, p1, mainRadius * 0.5f, streamCol, mainRadius * 0.7f);
            }
        }
    }
    string getName() override { return "Speed"; }
};

// ============================================================================
// 5. Calligraphic Brush: Authentic angled chisel nib quad sweep (45° angle)
// ============================================================================
class CalligraphicBrush : public Brush {
    float penAngle = 45.0f;
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        float nibWidth = std::max(2.5f, brushSensitivity * 9.0f);
        float rad = ofDegToRad(penAngle);
        ofVec2f nibOffset(cos(rad) * nibWidth * 0.5f, sin(rad) * nibWidth * 0.5f);

        ofPoint a0 = prev_p - nibOffset;
        ofPoint b0 = prev_p + nibOffset;
        ofPoint a1 = current_p - nibOffset;
        ofPoint b1 = current_p + nibOffset;

        // Swept quad between the two nib positions
        ofMesh mesh;
        mesh.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);
        mesh.addVertex(glm::vec3(a0.x, a0.y, 0));
        mesh.addColor(color);
        mesh.addVertex(glm::vec3(b0.x, b0.y, 0));
        mesh.addColor(color);
        mesh.addVertex(glm::vec3(a1.x, a1.y, 0));
        mesh.addColor(color);
        mesh.addVertex(glm::vec3(b1.x, b1.y, 0));
        mesh.addColor(color);

        ofSetColor(color);
        mesh.draw();

        // Stamped edge caps for crisp coverage
        ofSetLineWidth(1.5f);
        ofDrawLine(a1, b1);
    }
    string getName() override { return "Calligraphy"; }
};

// ============================================================================
// 6. Drip Brush: Organic paint runs and gravity-pooling ink trails
// ============================================================================
struct DripParticle {
    ofPoint position;
    ofVec2f velocity;
    ofColor color;
    float lifetime;
    float maxLifetime;
    float size;
};

class DripBrush : public Brush {
public:
    void setup() override {}
    void clear() override { drips.clear(); distanceSinceSpawn = 0; }
    void setCanvas(ofFbo* c) { canvasPtr = c; }
    void setCanvasSize(float w, float h) { canvasW = w; canvasH = h; }

    void update() override {
        bool anyAlive = false;
        for (auto it = drips.begin(); it != drips.end(); ) {
            it->velocity.y += gravity;
            it->velocity.x += ofRandom(-0.06f, 0.06f);
            it->velocity.x *= 0.96f;
            it->position += it->velocity;
            it->lifetime--;

            if (it->lifetime <= 0 || it->position.y > canvasH + 20.0f) {
                it = drips.erase(it);
                continue;
            }
            anyAlive = true;
            ++it;
        }

        if (anyAlive && canvasPtr) {
            canvasPtr->begin();
            for (const auto& drip : drips) {
                ofColor c = drip.color;
                float progress = drip.lifetime / drip.maxLifetime;
                c.a = (unsigned char)(drip.color.a * ofClamp(progress * 1.4f, 0.25f, 1.0f));
                drawStamp(drip.position, drip.size, c);
            }
            canvasPtr->end();
        }
    }

    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        float lineR = std::max(1.5f, brushSensitivity * 2.2f);
        drawStampedLine(prev_p, current_p, lineR, color, lineR * 0.4f);

        float dist = ofDist(current_p.x, current_p.y, prev_p.x, prev_p.y);
        float spacing = std::max(6.0f, brushSensitivity * 2.5f);
        if (ofRandom(1.0f) > dist / spacing) return;

        // Slow movement pools more ink -> higher chance of paint run
        float dripProb = ofMap(speed, 0.0f, 25.0f, 0.65f, 0.12f, true);
        if (ofRandom(1.0f) < dripProb) {
            DripParticle newDrip;
            newDrip.position = current_p + ofPoint(ofRandom(-3, 3), ofRandom(-1, 2));
            newDrip.velocity = ofVec2f(ofRandom(-0.25f, 0.25f), ofRandom(0.3f, 1.1f));
            newDrip.color = color;
            newDrip.maxLifetime = ofRandom(70, 180);
            newDrip.lifetime = newDrip.maxLifetime;
            newDrip.size = ofRandom(1.2f, 3.0f) * brushSensitivity;
            drips.push_back(newDrip);
        }
    }

    void drawLive() {
        for (const auto& drip : drips) {
            ofColor c = drip.color;
            float progress = drip.lifetime / drip.maxLifetime;
            c.a = (unsigned char)(drip.color.a * ofClamp(progress * 1.4f, 0.25f, 1.0f));
            drawStamp(drip.position, drip.size, c);
        }
    }

    string getName() override { return "Drip"; }

private:
    vector<DripParticle> drips;
    ofFbo* canvasPtr = nullptr;
    float distanceSinceSpawn = 0.0f;
    float gravity = 0.12f;
    float canvasW = 1920.0f, canvasH = 1080.0f;
};

// ============================================================================
// 7. Cascade Brush: Solitaire bouncing playing-card train
// ============================================================================
struct CascadeCard {
    ofVec2f pos, vel;
    float w, h;
    ofColor color;
    ofBlendMode blendMode = OF_BLENDMODE_ALPHA;
    int age = 0;
};

class CascadeBrush : public Brush {
public:
    void setup() override {}
    void clear() override { cards.clear(); }
    void updateSettings(ofColor color, float brushSensitivity, ofBlendMode blendMode) override {
        lastColor = color;
        lastW = brushSensitivity * 6.0f;
        lastH = lastW * 1.4f;
        lastBlendMode = blendMode;
    }

    void setCanvas(ofFbo* c) { canvasPtr = c; }
    void setCanvasSize(float w, float h) { canvasW = w; canvasH = h; }

    void update() override {
        for (auto it = cards.begin(); it != cards.end(); ) {
            if (it->age < 0) {
                it->age++;
                ++it;
                continue;
            }
            
            it->vel.y += 0.8f; // Gravity
            it->pos += it->vel;
            
            // Bounce on bottom
            if (it->pos.y + it->h / 2.0f > canvasH) {
                it->pos.y = canvasH - it->h / 2.0f;
                it->vel.y *= -0.82f; // Restitution
            }
            
            // Bounce on sides
            if (it->pos.x - it->w / 2.0f < 0) {
                it->pos.x = it->w / 2.0f;
                it->vel.x *= -1.0f;
            } else if (it->pos.x + it->w / 2.0f > canvasW) {
                it->pos.x = canvasW - it->w / 2.0f;
                it->vel.x *= -1.0f;
            }
            
            // Bake every frame to leave the classic Solitaire trail
            bakeCard(*it, false);
            
            it->age++;
            
            // Remove if it settled on the bottom or lived too long
            if (it->age > maxAge || (std::abs(it->vel.y) < 1.5f && it->pos.y + it->h / 2.0f >= canvasH - 0.1f)) {
                it = cards.erase(it);
            } else {
                ++it;
            }
        }
    }

    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        float dist = ofDist(current_p.x, current_p.y, prev_p.x, prev_p.y);
        float spacing = ofClamp(brushSensitivity * 2.0f, 10.0f, 60.0f);
        if (ofRandom(1.0f) > dist / spacing) return;

        lastPos = ofVec2f(current_p.x, current_p.y);
        lastW = brushSensitivity * 6.0f;
        lastH = lastW * 1.4f;
        lastColor = color;
        lastBlendMode = blendMode;

        // Draw card directly on path
        CascadeCard c;
        c.pos = lastPos;
        c.w = lastW;
        c.h = lastH;
        c.color = lastColor;
        c.blendMode = lastBlendMode;
        
        bakeCard(c, true);
    }

    void mouseReleased(ofPoint p) override {
        // Solitaire win effect: train of bouncing cards from release position
        int trainSize = (int)ofRandom(25.0f, 40.0f);
        
        // Pick a dominant horizontal direction so they fan out nicely, like the real game
        float dirX = (ofRandom(1.0f) > 0.5f) ? ofRandom(3.0f, 8.0f) : ofRandom(-8.0f, -3.0f);

        for (int i = 0; i < trainSize; i++) {
            CascadeCard c;
            c.pos = ofVec2f(p.x, p.y);
            c.vel = ofVec2f(dirX + ofRandom(-1.5f, 1.5f), ofRandom(-12.0f, -4.0f));
            c.w = lastW;
            c.h = lastH;
            c.color = lastColor;
            c.blendMode = lastBlendMode;
            c.age = -i * 3; // Stagger spawn for train effect
            
            if (cards.size() < maxCards) {
                cards.push_back(c);
            }
        }
    }

    void drawOverlay(ofFbo& renderTarget) {
        // Cards are baked directly to canvas, so overlay just draws any pending live ones if needed
        bool anyVisible = false;
        for (auto& c : cards) if (c.age >= 0) { anyVisible = true; break; }
        if (!anyVisible) return;

        renderTarget.begin();
        drawLive();
        renderTarget.end();
    }

    void drawLive() {
        bool blendSet = false;
        ofBlendMode currentMode = OF_BLENDMODE_ALPHA;
        for (auto& c : cards) {
            if (c.age < 0) continue;
            if (!blendSet || c.blendMode != currentMode) {
                ofEnableBlendMode(c.blendMode);
                currentMode = c.blendMode;
                blendSet = true;
            }
            drawCard(c);
        }
        if (blendSet) ofEnableAlphaBlending();
    }

    string getName() override { return "Cascade"; }

private:
    vector<CascadeCard> cards;
    ofFbo* canvasPtr = nullptr;
    float canvasW = 1920.0f, canvasH = 1080.0f;
    static constexpr int maxAge = 800;
    static constexpr int maxCards = 400;
    
    ofVec2f lastPos;
    float lastW = 50.0f;
    float lastH = 70.0f;
    ofColor lastColor = ofColor(255);
    ofBlendMode lastBlendMode = OF_BLENDMODE_ALPHA;

    void drawCard(CascadeCard& c) {
        ofSetColor(c.color);
        ofDrawRectangle(c.pos.x - c.w / 2.0f, c.pos.y - c.h / 2.0f, c.w, c.h);
        ofNoFill();
        ofSetColor(255, 255, 255, c.color.a);
        ofSetLineWidth(1.0f);
        ofDrawRectangle(c.pos.x - c.w / 2.0f, c.pos.y - c.h / 2.0f, c.w, c.h);
        ofFill();
    }

    void bakeCard(CascadeCard& c, bool canvasAlreadyBound) {
        if (!canvasPtr) return;
        if (canvasAlreadyBound) {
            drawCard(c);
            return;
        }
        canvasPtr->begin();
        ofEnableBlendMode(c.blendMode);
        drawCard(c);
        ofEnableAlphaBlending();
        canvasPtr->end();
    }
};

// ============================================================================
// 8. Ribbon Brush: Dynamic Verlet physics chain streamer
// ============================================================================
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

struct RibbonBundle {
    vector<RibbonStrand> strands;
    ofVec2f headTarget;
    int framesSinceTouch = 0;
};

class RibbonBrush : public Brush {
public:
    void setup() override {
        releaseAllBundles();
    }
    
    void clear() override {
        activeBundles.clear();
        strands.clear();
    }

    void setCanvas(ofFbo* c) { canvasPtr = c; }

    void mouseReleased(ofPoint p) override {
        releaseAllBundles();
    }

    void update() override {
        for (auto& b : activeBundles) {
            b.framesSinceTouch++;
            for (auto& s : b.strands) {
                stepPhysics(s, &b.headTarget);
                // Bake continuously so it draws a trail like a real brush!
                bakeStrand(s);
            }
        }
        for (auto it = activeBundles.begin(); it != activeBundles.end(); ) {
            if (it->framesSinceTouch > 180) {
                for (auto& s : it->strands) releaseStrand(s);
                it = activeBundles.erase(it);
            } else ++it;
        }

        for (auto& s : strands) {
            stepPhysics(s, nullptr);
            bakeStrand(s); // Also bake while settling
        }
        
        for (auto it = strands.begin(); it != strands.end(); ) {
            if (isSettled(*it)) {
                it = strands.erase(it); // Already baked continuously, just erase
            } else {
                ++it;
            }
        }
    }

    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        ofVec2f cur(current_p.x, current_p.y);
        ofVec2f prev(prev_p.x, prev_p.y);

        RibbonBundle* bundle = nullptr;
        float bestDist = 1e9f;
        for (auto& b : activeBundles) {
            float d = b.headTarget.distance(prev);
            if (d < bestDist) { bestDist = d; bundle = &b; }
        }

        if (!bundle || bestDist > 40.0f) {
            activeBundles.push_back(RibbonBundle{});
            bundle = &activeBundles.back();
            bundle->headTarget = prev;

            int strandCount = (int)ofClamp(1.0f + spatterSize / 15.0f, 1.0f, 4.0f);
            for (int i = 0; i < strandCount; i++) {
                RibbonStrand s;
                s.color = color;
                s.blendMode = blendMode;
                float jitter = ofRandom(-8.0f, 8.0f);
                for (int j = 0; j < particlesPerStrand; j++) {
                    RibbonParticle p;
                    // Add a tiny offset so they don't perfectly overlap and break relaxation
                    p.pos = prev + ofVec2f(jitter, (float)j * 0.5f);
                    p.oldPos = p.pos;
                    float taper = ofMap((float)j, 0, particlesPerStrand - 1, 1.0f, 0.15f);
                    p.radius = brushSensitivity * 6.0f * taper;
                    s.particles.push_back(p);
                }
                bundle->strands.push_back(s);
            }
        }

        bundle->headTarget = cur;
        bundle->framesSinceTouch = 0;
    }

    void drawOverlay(ofFbo& renderTarget) {
        if (activeBundles.empty() && strands.empty()) return;
        renderTarget.begin();
        drawLive();
        renderTarget.end();
    }

    void drawLive() {
        for (auto& b : activeBundles) for (auto& s : b.strands) drawStrand(s);
        for (auto& s : strands) drawStrand(s);
    }

    string getName() override { return "Ribbon"; }

private:
    vector<RibbonBundle> activeBundles;
    vector<RibbonStrand> strands;
    ofFbo* canvasPtr = nullptr;
    static constexpr int particlesPerStrand = 14;
    static constexpr float gravity = 0.25f;
    static constexpr float friction = 0.94f;
    static constexpr float restLength = 4.0f;
    static constexpr int maxAge = 240;

    void releaseStrand(RibbonStrand& s) {
        s.age = 0;
        if (!s.particles.empty()) s.particles[0].oldPos = s.particles[0].pos;
        strands.push_back(s);
    }

    void releaseAllBundles() {
        for (auto& b : activeBundles) for (auto& s : b.strands) releaseStrand(s);
        activeBundles.clear();
    }

    void stepPhysics(RibbonStrand& s, ofVec2f* headTarget) {
        s.age++;
        size_t startIdx = headTarget ? 1 : 0;
        for (size_t i = startIdx; i < s.particles.size(); i++) {
            RibbonParticle& p = s.particles[i];
            ofVec2f vel = (p.pos - p.oldPos) * friction;
            p.oldPos = p.pos;
            p.pos += vel;
            // Gravity removed so the ribbon doesn't fall off screen when released
        }
        if (headTarget && !s.particles.empty()) {
            s.particles[0].oldPos = s.particles[0].pos;
            s.particles[0].pos = *headTarget;
        }
        
        // Use 2 iterations instead of 14 (particlesPerStrand).
        // 14 iterations perfectly solved the constraint instantly, turning the ribbon into a rigid stick.
        // 2 iterations makes it elastic, allowing it to curve and wiggle organically.
        for (int iter = 0; iter < 2; iter++) {
            for (size_t i = 1; i < s.particles.size(); i++) {
                RibbonParticle& a = s.particles[i - 1];
                RibbonParticle& b = s.particles[i];
                ofVec2f delta = b.pos - a.pos;
                float dist = delta.length();
                if (dist < 0.0001f) continue;
                float diff = (dist - restLength) / dist;
                ofVec2f correction = delta * diff * 0.5f;
                if (i > 1 || !headTarget) a.pos += correction;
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

    ofMesh scratchMesh;

    void drawStrand(RibbonStrand& s) {
        if (s.particles.size() < 2) return;
        scratchMesh.clear();
        scratchMesh.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);
        ofMesh& mesh = scratchMesh;

        size_t n = s.particles.size();
        ofVec2f prevPerp;
        for (size_t i = 0; i < n; i++) {
            ofVec2f dir;
            if (i == 0) dir = s.particles[1].pos - s.particles[0].pos;
            else if (i == n - 1) dir = s.particles[i].pos - s.particles[i - 1].pos;
            else dir = s.particles[i + 1].pos - s.particles[i - 1].pos;
            if (dir.length() < 0.0001f) dir.set(1, 0);
            dir.normalize();
            ofVec2f perp(-dir.y, dir.x);

            if (i > 0 && perp.dot(prevPerp) < 0.0f) perp = -perp;
            prevPerp = perp;

            ofVec2f left = s.particles[i].pos + perp * s.particles[i].radius;
            ofVec2f right = s.particles[i].pos - perp * s.particles[i].radius;

            ofFloatColor col = s.color;
            col.a *= ofMap((float)i, 0, (float)(n - 1), 1.0f, 0.15f);

            mesh.addVertex(glm::vec3(left.x, left.y, 0));
            mesh.addColor(col);
            mesh.addVertex(glm::vec3(right.x, right.y, 0));
            mesh.addColor(col);
        }

        ofEnableBlendMode(s.blendMode);
        mesh.draw();
        ofEnableAlphaBlending();
    }

    void bakeStrand(RibbonStrand& s) {
        if (!canvasPtr) return;
        canvasPtr->begin();
        drawStrand(s);
        canvasPtr->end();
    }
};
