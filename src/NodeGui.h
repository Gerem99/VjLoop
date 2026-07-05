#pragma once
#include "ofMain.h"
#include "NodeGraph.h"
#include <memory>
#include <string>
#include <functional>

struct ActivePinInfo {
    std::string nodeId;
    std::string pinName;
    bool isInput;
    ofVec2f pos;
    PinType type;
};

class NodeGui {
public:
    NodeGui();
    ~NodeGui();
    
    void setup(NodeGraph* graph);
    void update();
    void draw();
    
    void mousePressed(int x, int y, int button);
    void mouseDragged(int x, int y, int button);
    void mouseReleased(int x, int y, int button);
    void keyPressed(int key);
    
    // Toggle active state of the overlay
    bool active = true;
    
    // Selection and dragging states
    std::string selectedNodeId = "";
    bool bDraggingNode = false;
    ofVec2f dragOffset;
    
    // Connection dragging states
    bool bDraggingConnection = false;
    std::string dragSourceNodeId = "";
    std::string dragSourcePinName = "";
    bool dragSourceIsInput = false;
    PinType dragPinType = PinType::FLOAT;
    ofVec2f dragStartPos;
    ofVec2f dragCurrentPos;
    
    // Sidebar slider dragging states
    bool bDraggingSlider = false;
    std::string draggingParamName = "";
    
    // Automatic layout
    void autoLayout();
    
    // Double click events
    ofEvent<std::shared_ptr<Node>> nodeDoubleClickedEvent;
    std::function<void(std::shared_ptr<Node>)> onNodeDoubleClicked;

private:
    NodeGraph* nodeGraph = nullptr;
    ofRectangle area;
    
    // Dropdown UI state
    bool bDropdownOpen = false;
    ofVec2f dropdownPos;
    std::string dropdownTargetPin;
    std::vector<std::string> dropdownOptions; // Workspace boundaries
    
    // Double click detection
    uint64_t lastClickTime = 0;
    std::string lastClickedNodeId = "";
    
    // Helpers
    ActivePinInfo getPinAtMouse(float mx, float my);
    std::string getNodeIdAtMouse(float mx, float my);
    ofColor getPinTypeColor(PinType type);
    void drawConnections();
    void drawSettingsPanel();
    void getParamRange(const std::string& name, float& minVal, float& maxVal);
};
