#pragma once
#include "ofMain.h"

// Floating "cheat sheet" overlay listing every keyboard shortcut in the app.
// Toggled with F1 (chosen because it's a dedicated help key that can't
// collide with any existing shortcut or with text typed into TextGenerator).
class HelpOverlay {
public:
    void setup();
    void draw();

    bool active = false;

private:
    struct Entry { std::string key; std::string action; };
    struct Section { std::string title; std::vector<Entry> entries; };
    std::vector<Section> sections;

    void drawSection(const Section& section, float x, float& y, float colWidth);
};
