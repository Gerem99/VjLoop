#pragma once
#include "ofMain.h"

class Brush {
public:
    virtual ~Brush() {}
    virtual void setup() = 0;
    virtual void update() = 0;
    virtual void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) = 0;
    virtual string getName() = 0;
    virtual void mouseReleased() {} // most brushes don't care; RibbonBrush uses it to let go of the strand it's dragging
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
        // 18 dabs, not the original 40 - this is called once per drag
        // sub-step (up to 32 of them) times up to 4 mirrors, so the per-call
        // count matters a lot for how heavy a fast Splatter stroke feels.
        for(int i=0; i<18; i++) {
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
        // Radius matches the single-dot fallback below - it was half that
        // (brushSensitivity/2) before, making the actual stroke render at
        // half the width of its own starting dot: a ~0.5px radius circle at
        // the default sensitivity, which is effectively invisible with no
        // anti-aliasing to soften it.
        if (prev_p.x != 0 || prev_p.y != 0) {
            drawStampedLine(prev_p, current_p, brushSensitivity, color, brushSensitivity * 0.4f);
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
public:
    void setup() override { distanceSinceSpawn = 0; }
    void setCanvas(ofFbo* c) { canvasPtr = c; }

    // Ages/falls every drip and re-stamps the live ones into the canvas -
    // called exactly once per real app frame, unlike draw() below which can
    // fire many times in a single frame (once per fast-drag sub-step, times
    // up to 4 mirrors). Spawning AND redrawing the whole accumulated particle
    // list from inside draw() meant a fast stroke could re-stamp hundreds of
    // drips dozens of times in one frame - that redraw storm was the "glitchy"
    // look. Splitting spawn (gated by distance, in draw()) from render (here,
    // once per frame) fixes both the runaway growth and the repeated redraws.
    void update() override {
        bool anyAlive = false;
        for (auto it = drips.begin(); it != drips.end(); ) {
            it->velocity.y += gravity;
            it->position += it->velocity;
            it->lifetime--;
            if (it->lifetime <= 0) { it = drips.erase(it); continue; }
            anyAlive = true;
            ++it;
        }
        if (anyAlive && canvasPtr) {
            canvasPtr->begin();
            for (const auto& drip : drips) {
                ofColor c = drip.color;
                c.a = (unsigned char)ofMap(drip.lifetime, 0, drip.maxLifetime, 0, drip.color.a);
                drawStamp(drip.position, drip.size, c);
            }
            canvasPtr->end();
        }
    }

    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        drawStampedLine(prev_p, current_p, brushSensitivity, color, brushSensitivity * 0.5f);

        distanceSinceSpawn += ofDist(current_p.x, current_p.y, prev_p.x, prev_p.y);
        float spacing = std::max(4.0f, brushSensitivity);
        if (distanceSinceSpawn < spacing) return;
        distanceSinceSpawn = 0;

        int numDrips = (int)ofRandom(1, 3);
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
    }
    string getName() override { return "Drip"; }

private:
    vector<DripParticle> drips;
    ofFbo* canvasPtr = nullptr;
    float distanceSinceSpawn = 0.0f;
    float gravity = 0.1f;
};

// --- Cascade ---------------------------------------------------------------
// Classic Windows Solitaire win-screen finale, per the actual reference: a
// DENSE train of many cards launched in extremely rapid succession, every
// single one tracing the exact same repeating parabolic bounce path (only
// offset in time) - that's what makes them overlap into one solid-looking
// "ribbon" of shingled cards instead of reading as separate falling objects.
// No rotation - cards stay upright throughout. The bounce holds a constant
// height (no settling/decay); a card's life just ends when it travels off
// the canvas. The "fan"/spread look in the reference comes from separate
// streams (separate piles - here, separate drag dabs), NOT from randomizing
// any one train's path, so there's deliberately zero per-card randomization
// in trajectory.
//
// Modeled as a closed-form curve rather than physics: every card in a train
// shares one origin, direction, speed, bounce amplitude, and period: its
// position is a pure function of its own elapsed time since launch. Physics
// integration (gravity + velocity, as the previous version did) can't
// guarantee two cards trace an identical path - tiny per-frame float drift
// compounds - and that identical-path property is exactly what the dense
// overlapping "shingle" look depends on.
struct CascadeCard {
    ofVec2f origin, dir; // shared per-train launch point and unit travel direction
    float speed;         // px/frame along dir - shared per train
    float amplitude;     // bounce height in px - shared per train
    float period;        // frames per bounce cycle - shared per train
    float w, h;
    ofColor color;
    ofBlendMode blendMode = OF_BLENDMODE_ALPHA;
    // Frames since this card launched. Starts NEGATIVE - the magnitude is its
    // stagger behind the head of the train, and the card is invisible until it
    // reaches 0. Fractional rather than an integer frame countdown so cards can
    // be spaced closer together than one frame of travel; see draw().
    float age = 0.0f;
};

class CascadeBrush : public Brush {
public:
    void setup() override { distanceSinceSpawn = 0; }

    void setCanvas(ofFbo* c) { canvasPtr = c; }
    void setCanvasSize(float w, float h) { canvasW = w; canvasH = h; }

    void update() override {
        for (auto& c : cards) c.age += 1.0f;
        for (auto it = cards.begin(); it != cards.end(); ) {
            if (it->age >= 0.0f && isDone(*it)) {
                bakeCard(*it, false);
                it = cards.erase(it);
            } else {
                ++it;
            }
        }
    }

    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        distanceSinceSpawn += ofDist(current_p.x, current_p.y, prev_p.x, prev_p.y);
        float spacing = ofClamp(brushSensitivity * 4.0f, 15.0f, 100.0f);
        if (distanceSinceSpawn < spacing) return;
        distanceSinceSpawn = 0;

        ofVec2f dir(current_p.x - prev_p.x, current_p.y - prev_p.y);
        if (dir.length() < 0.001f) dir.set(1.0f, 0.0f);
        dir.normalize();

        // spatterSize controls how long/dense this train's wave is, not
        // spread - every card below shares the exact same trajectory.
        int trainSize = (int)ofClamp(20.0f + spatterSize * 2.0f, 20.0f, 60.0f);
        float launchSpeed = ofClamp(brushSensitivity * 3.0f, 3.0f, 20.0f);
        float amplitude = ofClamp(brushSensitivity * 20.0f, 10.0f, 120.0f);
        float period = 20.0f; // frames per bounce cycle

        ofVec2f origin(current_p.x, current_p.y);
        float w = brushSensitivity * ofRandom(5.5f, 6.5f);

        // Hard cap on total live cards. Nothing here bounded card count
        // otherwise: a spawn can fire every ~15px of drag distance, each adds
        // up to 60 cards, and a card can stay alive up to 10s (maxAge) or
        // until it crosses the whole canvas - so a sustained multi-second
        // drag was spawning trains faster than earlier ones could finish
        // traveling off-canvas, growing the live count without bound and
        // tanking the frame rate. Bake the oldest cards in early to make room
        // rather than dropping new spawns, so the stream near your cursor -
        // the part you're actually watching - always stays live.
        while ((int)cards.size() + trainSize > maxCards && !cards.empty()) {
            bakeCard(cards.front(), true); // called from draw() - canvas is already bound
            cards.erase(cards.begin());
        }

        // Stagger between consecutive cards, in frames, sized so they land
        // about a quarter of a card-width apart along the path - that overlap
        // is what shingles them into one solid-looking ribbon.
        //
        // This has to be derived, not fixed. The old `startDelay = i * 2`
        // frames only shingled at sensitivity ~1: launchSpeed and amplitude
        // both scale with brushSensitivity while the stagger and period did
        // not, so by sensitivity 3.5 neighbours sat 21px apart along the path
        // (a full card width) PLUS up to ~28px perpendicular, because 2 frames
        // is a tenth of the bounce period and the parabola moves fastest right
        // at touch-down. That's a chain of separated squares, not a band.
        //
        // The bounce's peak perpendicular speed counts as much as the travel
        // speed here, so pace off the two combined.
        float maxPerpSpeed = amplitude * 4.0f / period; // |d(bounce)/dt| at touch-down
        float cardDt = ofClamp((w * 0.25f) / ofVec2f(launchSpeed, maxPerpSpeed).length(), 0.05f, 1.0f);

        for (int i = 0; i < trainSize; i++) {
            CascadeCard c;
            c.origin = origin;
            c.dir = dir;
            c.speed = launchSpeed;
            c.amplitude = amplitude;
            c.period = period;
            c.w = w;
            c.h = w * 1.4f; // playing-card aspect ratio
            c.color = color;
            c.blendMode = blendMode;
            c.age = -(float)i * cardDt;
            cards.push_back(c);
        }
    }

    // Drawn every frame while a card is still traveling; once it exits the
    // canvas it gets baked into the persistent canvas and stops appearing here.
    void drawOverlay(ofFbo& renderTarget) {
        bool anyVisible = false;
        for (auto& c : cards) if (c.age >= 0.0f) { anyVisible = true; break; }
        if (!anyVisible) return;

        renderTarget.begin();
        drawLive();
        renderTarget.end();
    }

    // Same as drawOverlay but issues the draw calls directly into whatever's
    // currently bound, for callers that already have their own transform/FBO
    // set up (e.g. AlchemyPlugin::drawPreview scaling into an arbitrary rect).
    // Blend mode is only re-set when it actually changes between consecutive
    // cards (the common case is every in-flight card sharing one mode).
    void drawLive() {
        bool blendSet = false;
        ofBlendMode currentMode = OF_BLENDMODE_ALPHA;
        for (auto& c : cards) {
            if (c.age < 0.0f) continue;
            if (!blendSet || c.blendMode != currentMode) {
                ofEnableBlendMode(c.blendMode);
                currentMode = c.blendMode;
                blendSet = true;
            }
            drawCard(c);
        }
        if (blendSet) ofDisableBlendMode();
    }

    string getName() override { return "Cascade"; }

private:
    vector<CascadeCard> cards;
    ofFbo* canvasPtr = nullptr;
    float distanceSinceSpawn = 0.0f;
    float canvasW = 1920.0f, canvasH = 1080.0f;
    static constexpr int maxAge = 600; // ~10s @60fps safety valve
    static constexpr int maxCards = 400; // hard cap on total live cards - see draw()

    // Pure function of elapsed time - every card with the same origin/dir/
    // speed/amplitude/period traces this exact curve, just time-shifted by
    // its own age. Bounce is a parabola (0 at each touch-down,
    // peak at mid-bounce) applied perpendicular to the travel direction, so
    // the train curves like a wavy tube along whatever angle you dragged.
    // Held at the origin for a not-yet-launched (negative age) card, which a
    // whole train can briefly be if it gets evicted the same frame it spawned.
    ofVec2f cardPos(CascadeCard& c) {
        float t = std::max(0.0f, c.age);
        ofVec2f perp(-c.dir.y, c.dir.x);
        float u = fmodf(t, c.period) / c.period;
        float bounce = c.amplitude * 4.0f * u * (1.0f - u);
        return c.origin + c.dir * (c.speed * t) - perp * bounce;
    }

    bool isDone(CascadeCard& c) {
        if (c.age > maxAge) return true;
        ofVec2f p = cardPos(c);
        return p.x < -c.w || p.x > canvasW + c.w || p.y < -c.h || p.y > canvasH + c.h;
    }

    void drawCard(CascadeCard& c) {
        // No rotation - the real cascade keeps cards upright the whole time.
        ofVec2f p = cardPos(c);
        ofSetColor(c.color);
        ofDrawRectangle(p.x - c.w / 2.0f, p.y - c.h / 2.0f, c.w, c.h);
        ofNoFill();
        ofSetColor(255, 255, 255, c.color.a);
        ofSetLineWidth(1.0f);
        ofDrawRectangle(p.x - c.w / 2.0f, p.y - c.h / 2.0f, c.w, c.h);
        ofFill();
    }

    // `canvasAlreadyBound` must be true when this is reached from draw():
    // AlchemyPlugin::mouseDragged holds canvas.begin() open for the whole
    // mouse event, and OF refuses to bind an FBO onto itself - bind() logs a
    // warning and pushes nothing, while the matching end() still pops the
    // framebuffer stack. So a nested begin/end here silently unbound the
    // canvas and sent the entire rest of the stroke to whatever framebuffer
    // was underneath, then left the outer end() logging "unbalanced fbo
    // bind/unbind". With the eviction cap firing on any sustained drag, that
    // was happening on essentially every stroke. Draw straight into the
    // already-bound canvas in that case, and leave blend state alone - it
    // belongs to the caller, which set it from this same drag event.
    void bakeCard(CascadeCard& c, bool canvasAlreadyBound) {
        if (!canvasPtr) return;
        if (canvasAlreadyBound) {
            drawCard(c);
            return;
        }
        canvasPtr->begin();
        ofEnableBlendMode(c.blendMode);
        drawCard(c);
        ofDisableBlendMode();
        canvasPtr->end();
    }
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

// One in-progress drag stream: a small bundle of parallel strands (for visual
// thickness) whose particle 0 is force-tracked to `headTarget` every frame
// while the stroke is active. AlchemyPlugin drives the SAME brush instance
// with up to 4 independent point streams per mouse event (main + up to 3
// mirrors), so each stream needs its own bundle/head rather than one shared
// brush-level target - otherwise mirrored strokes would stomp on each other.
struct RibbonBundle {
    vector<RibbonStrand> strands;
    ofVec2f headTarget;
    int framesSinceTouch = 0; // safety net: auto-release if nothing updates this bundle for a while (e.g. a missed mouseReleased)
};

class RibbonBrush : public Brush {
public:
    // Called on mousePressed - previous drag's bundles (if mouseReleased was
    // somehow missed) are flushed into the free/settling list first so they
    // don't linger stuck in head-anchored mode forever.
    void setup() override {
        releaseAllBundles();
    }

    void setCanvas(ofFbo* c) { canvasPtr = c; }

    void mouseReleased() override {
        releaseAllBundles();
    }

    void update() override {
        for (auto& b : activeBundles) {
            b.framesSinceTouch++;
            for (auto& s : b.strands) stepPhysics(s, &b.headTarget);
        }
        // If a bundle hasn't been fed a new head position in a long while
        // (e.g. the mouseReleased event genuinely never reached us), let it
        // go free rather than leaving it pinned mid-air forever. This needs
        // to be generous: AlchemyPlugin::mouseReleased() already calls this
        // brush's mouseReleased() unconditionally on every real mouse-up, so
        // this is only a last-resort fallback, not the normal release path.
        // It was 10 frames (~0.17s) before, which is well within a normal
        // pause between OS mouse-move events during a slow, careful drag -
        // so holding the button down but briefly not moving would falsely
        // "release" the strand, and the next real movement created a whole
        // new one from scratch while the old one fell away independently.
        // That mid-drag reset is what looked like a flicker/restart.
        for (auto it = activeBundles.begin(); it != activeBundles.end(); ) {
            if (it->framesSinceTouch > 180) {
                for (auto& s : it->strands) releaseStrand(s);
                it = activeBundles.erase(it);
            } else ++it;
        }

        for (auto& s : strands) stepPhysics(s, nullptr);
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

        // Identify which drag stream this call belongs to by proximity to its
        // last known head position - mirror streams land far apart spatially,
        // so nearest-bundle matching disambiguates them without needing an
        // explicit stream id threaded through the Brush interface.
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

            // Lay the strands down bunched at the start point. As the head
            // gets dragged away frame by frame, the chain constraint pulls
            // each one out into a trailing streamer behind the cursor - a
            // live "flag rippling behind the mouse" that's visible throughout
            // the drag, instead of the old design (a brand new short straight
            // strand spawned every few pixels) where dozens of fresh spawns
            // piled up and buried any visible settling motion until the drag
            // stopped - which is what made it look paused/frozen until release.
            int strandCount = (int)ofClamp(1 + spatterSize / 20.0f, 1.0f, 3.0f);
            for (int i = 0; i < strandCount; i++) {
                RibbonStrand s;
                s.color = color;
                s.blendMode = blendMode;
                float jitter = ofRandom(-6.0f, 6.0f);
                for (int j = 0; j < particlesPerStrand; j++) {
                    RibbonParticle p;
                    p.pos = prev + ofVec2f(jitter, 0.0f);
                    p.oldPos = p.pos;
                    float taper = ofMap((float)j, 0, particlesPerStrand - 1, 1.0f, 0.15f);
                    // 6x, not 2x - at the default sensitivity (1.0) the old
                    // scale gave a 2px-down-to-0.3px strand, which is close to
                    // invisible with no anti-aliasing to soften the edges.
                    // That's most of why it read as "just an instance" rather
                    // than a visible ribbon strip.
                    p.radius = brushSensitivity * 6.0f * taper;
                    s.particles.push_back(p);
                }
                bundle->strands.push_back(s);
            }
        }

        bundle->headTarget = cur;
        bundle->framesSinceTouch = 0;
    }

    // Drawn every frame on top of the persisted canvas while a strand is
    // still animating; once settled it gets baked in and stops appearing here.
    void drawOverlay(ofFbo& renderTarget) {
        if (activeBundles.empty() && strands.empty()) return;
        renderTarget.begin();
        drawLive();
        renderTarget.end();
    }

    // Same as drawOverlay but issues the draw calls directly into whatever's
    // currently bound, for callers that already have their own transform/FBO
    // set up (e.g. AlchemyPlugin::drawPreview scaling into an arbitrary rect).
    void drawLive() {
        for (auto& b : activeBundles) for (auto& s : b.strands) drawStrand(s);
        for (auto& s : strands) drawStrand(s);
    }

    string getName() override { return "Ribbon"; }

private:
    vector<RibbonBundle> activeBundles; // still being dragged - head force-tracked to the cursor
    vector<RibbonStrand> strands;       // released - free to droop/settle, then bake
    ofFbo* canvasPtr = nullptr;
    static constexpr int particlesPerStrand = 14;
    static constexpr float gravity = 0.25f;
    static constexpr float friction = 0.94f;
    static constexpr float restLength = 4.0f;
    static constexpr int maxAge = 240; // ~4s @60fps safety valve so numerical noise can't stall a strand forever

    // age was accumulating the entire time a strand was pinned to the cursor,
    // not just after release - so any drag longer than ~4s (maxAge) meant the
    // strand was already "expired" the instant you let go, skipping the
    // droop/settle animation entirely and baking it instantly wherever it
    // was. It resets here at the moment of release, since the timeout should
    // only ever measure how long it's been free-falling.
    //
    // Velocity is zeroed too: while pinned, a strand's head is jumped
    // straight to the cursor every frame (see stepPhysics), so pos - oldPos
    // at release time is really just the cursor's own velocity in its last
    // tracked frame, not anything the strand itself accumulated. Carrying
    // that into free-fall meant releasing mid-swipe launched the head off in
    // whatever direction you were last dragging - a "running start" instead
    // of just calmly starting to droop from rest.
    void releaseStrand(RibbonStrand& s) {
        s.age = 0;
        if (!s.particles.empty()) s.particles[0].oldPos = s.particles[0].pos;
        strands.push_back(s);
    }

    void releaseAllBundles() {
        for (auto& b : activeBundles) for (auto& s : b.strands) releaseStrand(s);
        activeBundles.clear();
    }

    // headTarget != nullptr: particle 0 is force-pinned to it every frame
    // (actively being dragged). headTarget == nullptr: fully free/settling.
    void stepPhysics(RibbonStrand& s, ofVec2f* headTarget) {
        s.age++;
        size_t startIdx = headTarget ? 1 : 0;
        for (size_t i = startIdx; i < s.particles.size(); i++) {
            RibbonParticle& p = s.particles[i];
            ofVec2f vel = (p.pos - p.oldPos) * friction;
            p.oldPos = p.pos;
            p.pos += vel;
            p.pos.y += gravity;
        }
        if (headTarget && !s.particles.empty()) {
            s.particles[0].oldPos = s.particles[0].pos; // no inherited velocity once released
            s.particles[0].pos = *headTarget;
        }
        // Chain-length constraint (keeps neighboring particles ~restLength
        // apart, like a rope). Each iteration only propagates a correction
        // one link further down the chain, so with 14 particles, 3
        // iterations can't get a head-movement correction all the way to the
        // tail within a single frame - during a normal-speed drag (the head
        // can jump 20-30px/frame against a 4px rest length) the chain was
        // stretching far past its rest length and only catching up over many
        // frames, which is what produced the oversized, wildly whipping
        // loops instead of a taut trailing ribbon. Matching the iteration
        // count to (roughly) the particle count lets a correction reach the
        // whole chain in one frame.
        for (int iter = 0; iter < particlesPerStrand; iter++) {
            for (size_t i = 1; i < s.particles.size(); i++) {
                RibbonParticle& a = s.particles[i - 1];
                RibbonParticle& b = s.particles[i];
                ofVec2f delta = b.pos - a.pos;
                float dist = delta.length();
                if (dist < 0.0001f) continue;
                float diff = (dist - restLength) / dist;
                ofVec2f correction = delta * diff * 0.5f;
                if (i > 1) a.pos += correction; // never move particle 0 - it's the anchor (dragged or resting)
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

    // Reused across calls instead of a local `ofMesh` per call - this is
    // called every frame for every live/settling strand, and a fresh mesh
    // means a fresh heap-allocated vertex/color buffer each time. Clearing
    // and rebuilding the same buffer avoids that per-frame churn.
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

            // A drooping/curling strand's local tangent can reverse direction
            // (tight curls, doubling back on itself), which flips this
            // "rotate tangent 90 degrees" perpendicular to the opposite side
            // from one vertex to the next. In a triangle strip that flip
            // twists the quad into a bowtie instead of a flat quad, which
            // renders as a thin diagonal sliver rather than a filled
            // rectangle - that's the dashed/chevron texture instead of a
            // smooth continuous band. Keeping the perpendicular on the same
            // side as the previous vertex (flipping it if the dot product
            // goes negative) keeps the strip from twisting.
            if (i > 0 && perp.dot(prevPerp) < 0.0f) perp = -perp;
            prevPerp = perp;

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
