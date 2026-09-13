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
    void mouseScrolled(int x, int y, float scrollY);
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
    ofRectangle getSaveBtnRect() const;
    ofRectangle area;
    
    // Dropdown UI state
    bool bDropdownOpen = false;
    ofVec2f dropdownPos;
    std::string dropdownTargetPin;
    std::vector<std::string> dropdownOptions; // Workspace boundaries
    
    // Double click detection
    uint64_t lastClickTime = 0;
    std::string lastClickedNodeId = "";
    
    // Sidebar scrolling - plugin nodes publish enough parameters to overflow
    // the panel, so the parameter list scrolls instead of running off-screen.
    float sidebarScroll = 0.0f;
    float sidebarContentH = 0.0f;

    // Sidebar parameter row metrics, shared by drawing and hit-testing so the
    // two can never drift apart.
    static constexpr float kParamRowH = 34.0f;
    static constexpr float kToggleRowH = 20.0f; // bool params need far less room
    static constexpr float kParamsTop = 120.0f;
    static constexpr float kSliderH = 10.0f;

    // Node box sizing
    static constexpr float kNodeHeaderH = 30.0f;
    static constexpr float kPinSpacing = 16.0f;

    // User-adjustable cap on how tall a node box may grow
    float maxNodeHeight = 320.0f;
    bool bDraggingMaxSize = false;
    ofRectangle getMaxSizeSliderRect() const;

    // The settings sidebar can be dragged by its title bar so it can be moved
    // off nodes it would otherwise cover.
    ofVec2f sidebarOffset{0, 0};
    bool bDraggingSidebar = false;
    ofVec2f sidebarDragOffset;

    // Helpers
    ActivePinInfo getPinAtMouse(float mx, float my);
    std::string getNodeIdAtMouse(float mx, float my);
    ofColor getPinTypeColor(PinType type);
    void drawConnections();
    void drawSettingsPanel();
    void getParamRange(const std::string& name, float& minVal, float& maxVal);
    ofRectangle getSidebarRect() const;
    void resizeNodesToPins();
};
