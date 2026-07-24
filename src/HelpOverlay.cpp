#include "HelpOverlay.h"

void HelpOverlay::setup() {
    sections.clear();

    sections.push_back({"GLOBAL", {
        {"` / ~", "Toggle Live Console"},
        {"\\", "Toggle Plugin Mode <-> Node Graph Mode"},
        {"F1", "Toggle this help"},
        {"Double-click Preview", "Toggle Master Preview fullscreen"},
    }});

    sections.push_back({"NODE GRAPH MODE", {
        {"TAB", "Toggle Node Editor GUI"},
        {"Double-click \"glsl\" node", "Open Live Console"},
    }});

    sections.push_back({"PLUGIN MODE", {
        {"TAB", "Toggle Input Manager panel"},
        {"SPACE", "Global Stop (deactivate all plugins)"},
    }});

    sections.push_back({"ALCHEMY (Plugin Mode)", {
        {"H", "Toggle mirror horizontal"},
        {"V", "Toggle mirror vertical"},
        {"Backspace", "Clear canvas"},
        {"1-8", "Select brush: Ribbon, Splatter, Trace,"},
        {"", "Pressure, Speed, Calligraphy, Drip, Square"},
        {"+ / -", "Increase / decrease brush size"},
    }});

    sections.push_back({"TEXT GENERATOR (Plugin Mode)", {
        {"(typing)", "Live text input - always capturing keys"},
        {"Backspace", "Delete last character"},
        {"Return", "Insert newline"},
        {"Esc", "Clear all text"},
    }});

    sections.push_back({"OTHER PLUGINS", {
        {"GlitchLibrary", "GUI-only, no dedicated keys"},
        {"LiveDatamosh", "GUI-only, no dedicated keys"},
        {"RuttEtra", "GUI-only, no dedicated keys"},
    }});

    sections.push_back({"LIVE CONSOLE (while open)", {
        {"Ctrl+E / Ctrl+D", "Toggle Terminal <-> GLSL editor focus"},
        {"F5", "Compile shader from editor"},
        {"Arrow keys", "Move cursor / recall command history"},
        {"Return", "Execute command / split editor line"},
        {"help / clear / list", "Console commands"},
        {"a | b | c", "Pipe-connect node textures"},
        {"node.param = val", "Set a node parameter"},
        {"disconnect node", "Clear a node's inputs"},
        {"generate node \"prompt\"", "AI-generate a GLSL shader"},
    }});
}

void HelpOverlay::drawSection(const Section& section, float x, float& y, float colWidth) {
    ofSetColor(255, 0, 128);
    ofDrawBitmapString(section.title, x, y);
    y += 8;
    ofSetColor(60, 60, 72);
    ofDrawLine(x, y, x + colWidth, y);
    y += 20;

    for (const auto& e : section.entries) {
        if (e.key.empty()) {
            // Continuation line (wrapped action text) - indent under the key column.
            ofSetColor(180, 180, 195);
            ofDrawBitmapString(e.action, x + 150, y);
        } else {
            ofSetColor(0, 255, 255);
            ofDrawBitmapString(e.key, x, y);
            ofSetColor(220, 220, 230);
            ofDrawBitmapString(e.action, x + 150, y);
        }
        y += 17;
    }
    y += 18; // gap before next section
}

void HelpOverlay::draw() {
    if (!active) return;

    ofPushStyle();
    ofEnableAlphaBlending();

    // Dim the app behind the popup rather than fully covering it, so it
    // reads as a floating window over your current work, not a mode switch.
    ofSetColor(0, 0, 0, 160);
    ofDrawRectangle(0, 0, ofGetWidth(), ofGetHeight());

    float panelW = std::min(920.0f, ofGetWidth() - 80.0f);
    float panelH = std::min(620.0f, ofGetHeight() - 80.0f);
    float panelX = (ofGetWidth() - panelW) * 0.5f;
    float panelY = (ofGetHeight() - panelH) * 0.5f;

    ofFill();
    ofSetColor(10, 10, 14, 245);
    ofDrawRectangle(panelX, panelY, panelW, panelH);
    ofNoFill();
    ofSetLineWidth(2);
    ofSetColor(255, 0, 128);
    ofDrawRectangle(panelX, panelY, panelW, panelH);
    ofFill();

    ofSetColor(255);
    ofDrawBitmapString("LOOP // KEYBOARD SHORTCUTS", panelX + 20, panelY + 30);
    ofSetColor(150, 150, 160);
    ofDrawBitmapString("F1 to close", panelX + panelW - 90, panelY + 30);
    ofSetColor(255, 0, 128);
    ofDrawLine(panelX, panelY + 45, panelX + panelW, panelY + 45);

    // Two-column layout: split the section list roughly in half by entry count
    // so both columns end up about the same height instead of alternating
    // strictly by section index.
    int totalEntries = 0;
    for (const auto& s : sections) totalEntries += 1 + (int)s.entries.size();
    int running = 0, splitIdx = (int)sections.size();
    for (size_t i = 0; i < sections.size(); i++) {
        running += 1 + (int)sections[i].entries.size();
        if (running >= totalEntries / 2) { splitIdx = (int)i + 1; break; }
    }

    float colWidth = (panelW - 60.0f) * 0.5f;
    float leftX = panelX + 20.0f;
    float rightX = panelX + 30.0f + colWidth;
    float leftY = panelY + 80.0f;
    float rightY = panelY + 80.0f;

    for (int i = 0; i < (int)sections.size(); i++) {
        if (i < splitIdx) drawSection(sections[i], leftX, leftY, colWidth);
        else drawSection(sections[i], rightX, rightY, colWidth);
    }

    ofPopStyle();
}
