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

class RibbonBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        canvas.begin();
        ofEnableBlendMode(blendMode);
        ofSetColor(color);
        ofSetLineWidth(brushSensitivity); 
        if (prev_p.x != 0 || prev_p.y != 0) {
            ofDrawLine(prev_p, current_p);
            ofDrawCircle(prev_p, brushSensitivity / 2.0f);
            ofDrawCircle(current_p, brushSensitivity / 2.0f);
        } else {
            ofDrawCircle(current_p, 2.0f * brushSensitivity);
        }
        ofDisableBlendMode();
        canvas.end();
    }
    string getName() override { return "Ribbon"; }
};

class SplatterBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        canvas.begin();
        ofEnableBlendMode(blendMode);
        ofSetColor(color);
        for(int i=0; i<40; i++) { 
            float randomSize = ofRandom(0.5, 2.0);
            if (ofRandom(0, 1) < 0.1) {
                randomSize = ofRandom(5.0, 15.0);
            } else if (ofRandom(0, 1) < 0.1) {
                randomSize = ofRandom(0.1, 0.5);
            }
            float offsetX = (spatterSize > 0) ? ofRandom(-spatterSize, spatterSize) : 0;
            float offsetY = (spatterSize > 0) ? ofRandom(-spatterSize, spatterSize) : 0;
            ofDrawCircle(current_p.x + offsetX, current_p.y + offsetY, randomSize * brushSensitivity);
        }
        ofDisableBlendMode();
        canvas.end();
    }
    string getName() override { return "Splatter"; }
};

class TraceBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        canvas.begin();
        ofEnableBlendMode(blendMode);
        ofSetColor(color);
        ofSetLineWidth(brushSensitivity); 
        if (prev_p.x != 0 || prev_p.y != 0) {
            ofDrawLine(prev_p, current_p);
            ofDrawCircle(prev_p, brushSensitivity / 2.0f);
            ofDrawCircle(current_p, brushSensitivity / 2.0f);
        } else {
            ofDrawCircle(current_p, 1.0f * brushSensitivity);
        }
        ofDisableBlendMode();
        canvas.end();
    }
    string getName() override { return "Trace"; }
};

class PressureBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        float size = ofMap(speed, 0, 100, 1, 20, true) * brushSensitivity;
        canvas.begin();
        ofEnableBlendMode(blendMode);
        ofSetColor(color);
        ofDrawCircle(current_p, size);
        ofDisableBlendMode();
        canvas.end();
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
        canvas.begin();
        ofEnableBlendMode(blendMode);
        ofSetColor(newColor);
        ofDrawCircle(current_p, 3.0f * brushSensitivity);
        ofDisableBlendMode();
        canvas.end();
    }
    string getName() override { return "Speed"; }
};

class CalligraphicBrush : public Brush {
    float penAngle = 45.0; 
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        canvas.begin();
        ofEnableBlendMode(blendMode);
        ofSetColor(color);

        if (prev_p.x != 0 || prev_p.y != 0) {
            float angle = atan2(current_p.y - prev_p.y, current_p.x - prev_p.x);
            float angleDiff = ofRadToDeg(angle) - penAngle;
            float thickness = abs(cos(ofDegToRad(angleDiff))) * brushSensitivity + 1;
            ofSetLineWidth(thickness);
            ofDrawLine(prev_p, current_p);
            ofDrawCircle(prev_p, thickness / 2.0f);
            ofDrawCircle(current_p, thickness / 2.0f);
        } else {
            ofDrawCircle(current_p, 2.0f * brushSensitivity);
        }
        ofDisableBlendMode();
        canvas.end();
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
        canvas.begin();
        ofEnableBlendMode(blendMode);
        ofSetColor(color);
        ofSetLineWidth(brushSensitivity);
        ofDrawLine(prev_p, current_p);
        ofDrawCircle(prev_p, brushSensitivity / 2.0f);
        ofDrawCircle(current_p, brushSensitivity / 2.0f);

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
            ofSetColor(drip.color, ofMap(drip.lifetime, 0, drip.maxLifetime, 0, drip.color.a));
            ofDrawCircle(drip.position, drip.size);
        }
        ofDisableBlendMode();
        canvas.end();
    }
    string getName() override { return "Drip"; }
};

class SquareBrush : public Brush {
public:
    void setup() override {}
    void update() override {}
    void draw(ofFbo &canvas, ofPoint current_p, ofPoint prev_p, float speed, ofColor color, float brushSensitivity, float spatterSize, ofBlendMode blendMode) override {
        canvas.begin();
        ofEnableBlendMode(blendMode);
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
        
        ofDisableBlendMode();
        canvas.end();
    }
    string getName() override { return "Square"; }
};
