#include "AlcShape.h"

bool AlcShape::lineSmoothing = true;

void AlcShape::curveTo(glm::vec2 p) {
    if (!lineSmoothing) { lineTo(p); return; }
    if (hasLastPoint && p == lastPoint) return;

    // At the start just draw lines so smaller marks can be made
    if (totalPoints < startPoints) {
        segs.push_back({AlcSeg::LINE, {}, {}, p});
        savePoints(p);
        markDirty();
    } else {
        float movement = glm::distance(p, lastPoint);
        if (movement > minDistance) {
            // Quadratic curve: control = last raw point, endpoint = midpoint
            glm::vec2 mid = (lastPoint + p) * 0.5f;
            segs.push_back({AlcSeg::QUAD, lastPoint, {}, mid});
            savePoints(p);
            markDirty();
        }
    }
}

void AlcShape::lineTo(glm::vec2 p) {
    if (hasLastPoint && p == lastPoint) return;
    if (totalPoints < startPoints) {
        segs.push_back({AlcSeg::LINE, {}, {}, p});
        savePoints(p);
        markDirty();
    } else {
        float movement = glm::distance(p, lastPoint);
        if (movement > minDistance) {
            segs.push_back({AlcSeg::LINE, {}, {}, p});
            savePoints(p);
            markDirty();
        }
    }
}

void AlcShape::spineTo(glm::vec2 p, float width, bool penLocationChanged) {
    penShape = true;
    if (!penLocationChanged) return;
    if (spine.empty()) {
        spine.push_back(p);
        spineWidth.push_back(width);
    } else {
        if (glm::distance(p, spine.back()) > minDistanceSpine) {
            spine.push_back(p);
            spineWidth.push_back(width);
            createSpine();
        }
    }
}

void AlcShape::createSpine() {
    if (spine.empty()) return;
    setPoint(spine[0]);
    // Outer points
    for (size_t i = 1; i < spine.size(); i++) {
        glm::vec2 p2 = spine[i - 1];
        glm::vec2 p1 = spine[i];
        curveTo(rightAngle(p1, p2, spineWidth[i]));
    }
    // Inner points, walking back
    for (size_t j = 1; j < spine.size(); j++) {
        size_t index = spine.size() - j;
        glm::vec2 p2 = spine[index];
        glm::vec2 p1 = spine[index - 1];
        curveTo(rightAngle(p1, p2, spineWidth[index]));
    }
    closePath();
}

static void transformSegs(std::vector<AlcSeg>& segs, const std::function<glm::vec2(glm::vec2)>& f) {
    for (auto& s : segs) {
        s.c1 = f(s.c1);
        s.c2 = f(s.c2);
        s.p = f(s.p);
    }
}

void AlcShape::move(float dx, float dy) {
    transformSegs(segs, [&](glm::vec2 v) { return v + glm::vec2(dx, dy); });
    for (auto& s : spine) s += glm::vec2(dx, dy);
    markDirty();
}

void AlcShape::scale(float sx, float sy) {
    transformSegs(segs, [&](glm::vec2 v) { return glm::vec2(v.x * sx, v.y * sy); });
    for (auto& s : spine) s = {s.x * sx, s.y * sy};
    markDirty();
}

void AlcShape::scaleAbout(float s, glm::vec2 c) {
    transformSegs(segs, [&](glm::vec2 v) { return c + (v - c) * s; });
    for (auto& sp : spine) sp = c + (sp - c) * s;
    markDirty();
}

void AlcShape::rotate(float theta) {
    ofRectangle b = getBounds();
    glm::vec2 c(b.x + b.width / 2, b.y + b.height / 2);
    float ct = cosf(theta), st = sinf(theta);
    transformSegs(segs, [&](glm::vec2 v) {
        glm::vec2 d = v - c;
        return c + glm::vec2(d.x * ct - d.y * st, d.x * st + d.y * ct);
    });
    markDirty();
}

void AlcShape::reflectH(float axisX) {
    transformSegs(segs, [&](glm::vec2 v) { return glm::vec2(axisX * 2 - v.x, v.y); });
    for (auto& s : spine) s.x = axisX * 2 - s.x;
    if (hasGradient) { gradP1.x = axisX * 2 - gradP1.x; gradP2.x = axisX * 2 - gradP2.x; }
    markDirty();
}

void AlcShape::reflectV(float axisY) {
    transformSegs(segs, [&](glm::vec2 v) { return glm::vec2(v.x, axisY * 2 - v.y); });
    for (auto& s : spine) s.y = axisY * 2 - s.y;
    if (hasGradient) { gradP1.y = axisY * 2 - gradP1.y; gradP2.y = axisY * 2 - gradP2.y; }
    markDirty();
}

std::vector<glm::vec2> AlcShape::getPoints() const {
    std::vector<glm::vec2> list;
    list.reserve(segs.size());
    for (const auto& s : segs) {
        if (s.type != AlcSeg::CLOSE) list.push_back(s.p);
    }
    return list;
}

void AlcShape::setFromPoints(const std::vector<glm::vec2>& pts) {
    segs.clear();
    for (size_t i = 0; i < pts.size(); i++) {
        segs.push_back({i == 0 ? AlcSeg::MOVE : AlcSeg::LINE, {}, {}, pts[i]});
    }
    totalPoints = (int)pts.size();
    markDirty();
}

glm::vec2 AlcShape::currentPoint() const {
    for (auto it = segs.rbegin(); it != segs.rend(); ++it) {
        if (it->type != AlcSeg::CLOSE) return it->p;
    }
    return {0, 0};
}

ofPolyline AlcShape::sampled() const {
    ofPolyline poly;
    glm::vec2 cur{0, 0};
    for (const auto& s : segs) {
        switch (s.type) {
            case AlcSeg::MOVE:
                poly.addVertex(s.p.x, s.p.y);
                cur = s.p;
                break;
            case AlcSeg::LINE:
                poly.addVertex(s.p.x, s.p.y);
                cur = s.p;
                break;
            case AlcSeg::QUAD: {
                for (int i = 1; i <= 8; i++) {
                    float t = i / 8.0f;
                    float u = 1 - t;
                    glm::vec2 pt = u * u * cur + 2 * u * t * s.c1 + t * t * s.p;
                    poly.addVertex(pt.x, pt.y);
                }
                cur = s.p;
                break;
            }
            case AlcSeg::CUBIC: {
                for (int i = 1; i <= 8; i++) {
                    float t = i / 8.0f;
                    float u = 1 - t;
                    glm::vec2 pt = u * u * u * cur + 3 * u * u * t * s.c1 + 3 * u * t * t * s.c2 + t * t * t * s.p;
                    poly.addVertex(pt.x, pt.y);
                }
                cur = s.p;
                break;
            }
            case AlcSeg::CLOSE:
                poly.close();
                break;
        }
    }
    return poly;
}

ofRectangle AlcShape::getBounds() const {
    ofPolyline poly = sampled();
    if (poly.size() == 0) return ofRectangle();
    return poly.getBoundingBox();
}

bool AlcShape::contains(glm::vec2 pt) const {
    ofPolyline poly = sampled();
    if (poly.size() < 3) return false;
    return poly.inside(pt.x, pt.y);
}

void AlcShape::rebuild() {
    cache.clear();
    cache.setPolyWindingMode(OF_POLY_WINDING_NONZERO);
    glm::vec2 cur{0, 0};
    bool started = false;
    for (const auto& s : segs) {
        switch (s.type) {
            case AlcSeg::MOVE:
                cache.moveTo(s.p.x, s.p.y);
                cur = s.p; started = true;
                break;
            case AlcSeg::LINE:
                if (!started) { cache.moveTo(s.p.x, s.p.y); started = true; }
                else cache.lineTo(s.p.x, s.p.y);
                cur = s.p;
                break;
            case AlcSeg::QUAD: {
                // Convert quadratic to cubic bezier
                glm::vec2 c1 = cur + (s.c1 - cur) * (2.0f / 3.0f);
                glm::vec2 c2 = s.p + (s.c1 - s.p) * (2.0f / 3.0f);
                cache.bezierTo(c1.x, c1.y, c2.x, c2.y, s.p.x, s.p.y);
                cur = s.p;
                break;
            }
            case AlcSeg::CUBIC:
                cache.bezierTo(s.c1.x, s.c1.y, s.c2.x, s.c2.y, s.p.x, s.p.y);
                cur = s.p;
                break;
            case AlcSeg::CLOSE:
                cache.close();
                break;
        }
    }
    dirty = false;
}

ofColor AlcShape::gradientColorAt(glm::vec2 v) const {
    glm::vec2 d = gradP2 - gradP1;
    float len2 = glm::dot(d, d);
    float t = (len2 > 0) ? ofClamp(glm::dot(v - gradP1, d) / len2, 0.0f, 1.0f) : 0.0f;
    return gradC1.getLerped(gradC2, t);
}

void AlcShape::drawGradient() {
    if (dirty) rebuild();
    if (style == STYLE_FILL) {
        cache.setFilled(true);
        ofMesh mesh = cache.getTessellation();
        mesh.clearColors();
        for (size_t i = 0; i < mesh.getNumVertices(); i++) {
            auto v = mesh.getVertex(i);
            mesh.addColor(gradientColorAt({v.x, v.y}));
        }
        mesh.draw();
    } else {
        ofSetLineWidth(std::max(lineWidth, 1.0f));
        for (auto& outline : cache.getOutline()) {
            ofMesh mesh;
            mesh.setMode(outline.isClosed() ? OF_PRIMITIVE_LINE_LOOP : OF_PRIMITIVE_LINE_STRIP);
            for (auto& v : outline.getVertices()) {
                mesh.addVertex(v);
                mesh.addColor(gradientColorAt({v.x, v.y}));
            }
            mesh.draw();
        }
        ofSetLineWidth(1);
    }
}

void AlcShape::drawThickStroke(ofColor c) {
    // GL line width is capped (~10px on macOS), so wide strokes are drawn
    // as filled capsule geometry: quads between points, circles as
    // round caps/joins - matching Java2D's round BasicStroke.
    float r = lineWidth * 0.5f;
    ofPushStyle();
    ofFill();
    ofSetColor(c);
    ofPolyline poly = sampled();
    auto& vs = poly.getVertices();
    for (size_t i = 0; i < vs.size(); i++) {
        ofDrawCircle(vs[i].x, vs[i].y, r);
        if (i + 1 < vs.size()) {
            glm::vec2 a(vs[i].x, vs[i].y), b(vs[i + 1].x, vs[i + 1].y);
            glm::vec2 d = b - a;
            float len = glm::length(d);
            if (len > 0.0001f) {
                d /= len;
                glm::vec2 n(-d.y * r, d.x * r);
                ofMesh m;
                m.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);
                m.addVertex({a.x + n.x, a.y + n.y, 0});
                m.addVertex({a.x - n.x, a.y - n.y, 0});
                m.addVertex({b.x + n.x, b.y + n.y, 0});
                m.addVertex({b.x - n.x, b.y - n.y, 0});
                m.draw();
            }
        }
    }
    ofPopStyle();
}

void AlcShape::draw() {
    if (segs.empty()) return;
    ofColor c = color;
    c.a = alpha;
    if (hasGradient) {
        drawGradient();
        return;
    }
    if (style == STYLE_STROKE && lineWidth > 2.0f) {
        drawThickStroke(c);
        return;
    }
    if (dirty) rebuild();
    if (style == STYLE_FILL) {
        cache.setFilled(true);
        cache.setColor(c);
    } else {
        cache.setFilled(false);
        cache.setStrokeWidth(std::max(lineWidth, 0.3f));
        cache.setStrokeColor(c);
    }
    cache.draw();
}
