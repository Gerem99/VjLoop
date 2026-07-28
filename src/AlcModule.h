// AlcModule - base class for Create and Affect modules,
// port of org.alchemy.core.AlcModule (Alchemy project, GPL v3)
#pragma once
#include "ofMain.h"
#include "AlcCanvas.h"

class AlcModule {
public:
    virtual ~AlcModule() {}

    AlcCanvas* canvas = nullptr;
    ofParameterGroup params;

    virtual std::string getName() = 0;

    virtual void setup() {}       // module selected for the first time
    virtual void reselect() {}    // module re-selected / toggled on
    virtual void deselect() {}    // module deselected / toggled off
    virtual void cleared() {}     // canvas was cleared
    virtual void commited() {}    // shapes were committed

    virtual void update() {}      // once per frame while active
    virtual void affect() {}      // affect modules: transform create/affect shapes

    virtual void mousePressed(glm::vec2 p) {}
    virtual void mouseDragged(glm::vec2 p) {}
    virtual void mouseMoved(glm::vec2 p) {}
    virtual void mouseReleased(glm::vec2 p) {}
    virtual void keyPressed(int key) {}
    virtual void keyReleased(int key) {}
};
