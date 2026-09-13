#include "NodeGui.h"
#include "DataPool.h"

NodeGui::NodeGui() {
    // Default workspace viewport
    area.set(20, 80, 1200, 520);
}

NodeGui::~NodeGui() {}

void NodeGui::setup(NodeGraph* graph) {
    nodeGraph = graph;
    
    // Set dynamic area size based on current window size
    area.x = 20;
    area.y = 80;
    area.width = ofGetWidth() - 360; // Room for settings sidebar
    area.height = std::max(400.0f, ofGetHeight() - area.y - 20.0f);

    autoLayout();
}

ofRectangle NodeGui::getSidebarRect() const {
    return ofRectangle(area.x + area.width + 20 + sidebarOffset.x,
                       area.y + sidebarOffset.y, 300, area.height);
}

// Slider capping node box height, drawn along the top of the workspace.
ofRectangle NodeGui::getMaxSizeSliderRect() const {
    return ofRectangle(area.x + area.width - 210.0f, area.y - 22.0f, 200.0f, 10.0f);
}

ofRectangle NodeGui::getSaveBtnRect() const {
    return ofRectangle(area.x + 10.0f, area.y - 30.0f, 120.0f, 25.0f);
}

// Size each node box to the number of pins it actually has. Plugin nodes
// publish every parameter as a pin, so the old fixed 140px box squeezed 20+
// pins into a few pixels each and the labels became an unreadable smear.
void NodeGui::resizeNodesToPins() {
    if (!nodeGraph) return;
    for (auto& pair : nodeGraph->getNodes()) {
        auto& node = pair.second;
        if (!node) continue;
        if (node->collapsed) {
            node->size.y = kNodeHeaderH;
            continue;
        }
        size_t rows = std::max(node->inputs.size(), node->outputs.size());
        float wanted = kNodeHeaderH + (rows + 1) * kPinSpacing;
        // Never taller than the user's cap or the workspace, so a node can
        // always be dragged.
        float cap = std::min(maxNodeHeight, std::max(140.0f, area.height - 20.0f));
        node->size.y = ofClamp(wanted, 140.0f, std::max(140.0f, cap));
    }
}

void NodeGui::mouseScrolled(int x, int y, float scrollY) {
    if (!active) return;
    if (!getSidebarRect().inside(x, y)) return;
    float maxScroll = std::max(0.0f, sidebarContentH - (area.height - kParamsTop - 20.0f));
    sidebarScroll = ofClamp(sidebarScroll - scrollY * 20.0f, 0.0f, maxScroll);
}

void NodeGui::update() {
    if (!active || !nodeGraph) return;

    // Keep area updated in case window resizes. The workspace runs to the
    // bottom of the window rather than stopping short of it: the lower band
    // used to be reserved for the plugin-mode dashboard, which isn't drawn in
    // node mode, so it was dead space nodes couldn't be dragged into. The
    // master preview floats over this region and can be moved out of the way.
    area.x = 20;
    area.y = 80;
    area.height = std::max(400.0f, ofGetHeight() - area.y - 20.0f);
    // Always reserve the sidebar's space, selected or not - resizing the
    // canvas on selection change moved the drag-clamp bounds mid-gesture
    // and made nodes near the right edge jump when grabbed.
    area.width = ofGetWidth() - 360;

    resizeNodesToPins();
}

void NodeGui::draw() {
    if (!active || !nodeGraph) return;
    
    ofPushStyle();
    
    // Workspace background and grid removed, as ofApp.cpp already handles it globally.
    
    // 1. Max node height slider, along the top edge of the workspace
    {
        ofRectangle sr = getMaxSizeSliderRect();
        ofFill();
        ofSetColor(40, 40, 50);
        ofDrawRectangle(sr);
        float pct = ofMap(maxNodeHeight, 60.0f, 600.0f, 0.0f, 1.0f, true);
        ofSetColor(255, 0, 128);
        ofDrawRectangle(sr.x, sr.y, sr.width * pct, sr.height);
        ofNoFill();
        ofSetLineWidth(1);
        ofSetColor(bDraggingMaxSize ? ofColor(0, 255, 255) : ofColor(120, 120, 130));
        ofDrawRectangle(sr);
        ofNoFill();
        ofSetLineWidth(1);
        ofSetColor(bDraggingMaxSize ? ofColor(0, 255, 255) : ofColor(120, 120, 130));
        ofDrawRectangle(sr);
        ofFill();
        ofSetColor(140, 140, 150);
        ofDrawBitmapString("Max node height: " + ofToString((int)maxNodeHeight),
                           sr.x - 230.0f, sr.y + 9.0f);
    }
    
    // 1.5 Draw Save Button
    {
        ofRectangle sbtn = getSaveBtnRect();
        bool hovering = sbtn.inside(ofGetMouseX(), ofGetMouseY());
        ofFill();
        ofSetColor(hovering ? ofColor(0, 180, 180) : ofColor(0, 120, 120));
        ofDrawRectangle(sbtn);
        ofSetColor(255);
        ofDrawBitmapString("SAVE GRAPH", sbtn.x + 20, sbtn.y + 17);
    }

    // 2. Draw connections
    drawConnections();
    
    // 3. Draw nodes
    ofPushStyle();
    for (auto& pair : nodeGraph->getNodes()) {
        auto node = pair.second;
        bool isSelected = (node->id == selectedNodeId);
        
        // Node Box Shadow/Backing
        ofFill();
        ofSetColor(5, 5, 8, 150);
        ofDrawRectangle(node->pos.x + 4, node->pos.y + 4, node->size.x, node->size.y);
        
        // Node Box Body
        ofSetColor(22, 22, 28, 245);
        ofDrawRectangle(node->pos.x, node->pos.y, node->size.x, node->size.y);
        
        // Title Bar Header
        if (isSelected) {
            ofSetColor(0, 255, 255, 30); // Neon Cyan overlay
        } else {
            ofSetColor(32, 32, 40);
        }
        ofDrawRectangle(node->pos.x, node->pos.y, node->size.x, 30);
        
        // Border
        ofNoFill();
        if (isSelected) {
            ofSetLineWidth(2.5);
            ofSetColor(0, 255, 255); // Neon Cyan for active selection
        } else {
            ofSetLineWidth(1.5);
            ofSetColor(70, 70, 80);
        }
        ofDrawRectangle(node->pos.x, node->pos.y, node->size.x, node->size.y);
        
        // Neon stripe below title bar
        ofSetLineWidth(2);
        ofSetColor(isSelected ? ofColor(0, 255, 255) : ofColor(255, 0, 128)); // Cyan/Pink accent
        ofDrawLine(node->pos.x, node->pos.y + 30, node->pos.x + node->size.x, node->pos.y + 30);
        
        // Draw texts
        ofFill();
        ofSetColor(255);
        ofDrawBitmapString(node->id, node->pos.x + 10, node->pos.y + 20);
        
        ofSetColor(140, 140, 150);
        std::string typeShort = node->typeName;
        if (typeShort.find("Node") != std::string::npos) {
            typeShort = typeShort.substr(0, typeShort.find("Node"));
        }
        float typeX = node->pos.x + node->size.x - typeShort.length() * 8.0f - 10.0f;
        ofDrawBitmapString(typeShort, typeX, node->pos.y + 20);

        // Collapsed: header only, no pins or body content
        if (node->collapsed) {
            ofSetColor(255, 0, 128);
            ofDrawBitmapString("+", node->pos.x + node->size.x - 12.0f, node->pos.y + 20);
            continue;
        }

        // Draw input pins
        float inputSpacing = (node->size.y - 30.0f) / (node->inputs.size() + 1);
        for (size_t i = 0; i < node->inputs.size(); i++) {
            float px = node->pos.x;
            float py = node->pos.y + 30.0f + (i + 1) * inputSpacing;
            
            ofColor color = getPinTypeColor(node->inputs[i].type);
            bool isHovered = (ofVec2f(ofGetMouseX(), ofGetMouseY()).distance(ofVec2f(px, py)) <= 8.0f);
            
            // Check if this pin is a valid connection destination
            bool isValidTarget = false;
            if (bDraggingConnection && !dragSourceIsInput && dragSourceNodeId != node->id && dragPinType == node->inputs[i].type) {
                isValidTarget = true;
            }
            
            ofPushStyle();
            if (isValidTarget) {
                float pulse = sin(ofGetElapsedTimef() * 12.0f) * 0.5f + 0.5f;
                ofSetColor(color.r, color.g, color.b, 80 + pulse * 175);
                ofDrawCircle(px, py, isHovered ? 9.0f : 7.0f);
            }
            
            ofFill();
            ofSetColor(color);
            ofDrawCircle(px, py, isHovered ? 7.0f : 4.5f);
            
            ofNoFill();
            ofSetLineWidth(1.5);
            if (!node->inputs[i].connectedNodeId.empty()) {
                ofSetColor(255); // Connected indicator
            } else {
                ofSetColor(color.r, color.g, color.b, 80);
            }
            ofDrawCircle(px, py, isHovered ? 7.0f : 4.5f);
            ofPopStyle();
            
            // Text Label
            ofSetColor(200, 200, 210);
            ofDrawBitmapString(node->inputs[i].name, px + 12, py + 4);
        }
        
        // Draw output pins
        float outputSpacing = (node->size.y - 30.0f) / (node->outputs.size() + 1);
        for (size_t i = 0; i < node->outputs.size(); i++) {
            float px = node->pos.x + node->size.x;
            float py = node->pos.y + 30.0f + (i + 1) * outputSpacing;
            
            ofColor color = getPinTypeColor(node->outputs[i].type);
            bool isHovered = (ofVec2f(ofGetMouseX(), ofGetMouseY()).distance(ofVec2f(px, py)) <= 8.0f);
            
            ofPushStyle();
            ofFill();
            ofSetColor(color);
            ofDrawCircle(px, py, isHovered ? 7.0f : 4.5f);
            
            ofNoFill();
            ofSetLineWidth(1.5);
            ofSetColor(255);
            ofDrawCircle(px, py, isHovered ? 7.0f : 4.5f);
            ofPopStyle();
            
            // Text Label
            ofSetColor(200, 200, 210);
            std::string pName = node->outputs[i].name;
            float textW = pName.length() * 8.0f;
            ofDrawBitmapString(pName, px - 12 - textW, py + 4);
        }
        
        node->drawNodeOverlay(node->pos.x, node->pos.y, node->size.x, node->size.y);
    }
    ofPopStyle();
    
    // 4. Draw settings sidebar panel
    drawSettingsPanel();
    
    // 5. Draw overlay dropdown menu
    if (bDropdownOpen) {
        float dropW = 150;
        float itemH = 25;
        float dropH = dropdownOptions.size() * itemH;
        
        ofPushStyle();
        // Background
        ofFill();
        ofSetColor(20, 20, 28, 240);
        ofDrawRectangle(dropdownPos.x, dropdownPos.y, dropW, dropH);
        
        // Border
        ofNoFill();
        ofSetLineWidth(1.5);
        ofSetColor(0, 255, 255);
        ofDrawRectangle(dropdownPos.x, dropdownPos.y, dropW, dropH);
        
        // Items
        for (size_t i = 0; i < dropdownOptions.size(); i++) {
            float itemY = dropdownPos.y + i * itemH;
            
            bool isHovered = (ofGetMouseX() >= dropdownPos.x && ofGetMouseX() <= dropdownPos.x + dropW &&
                              ofGetMouseY() >= itemY && ofGetMouseY() <= itemY + itemH);
                              
            if (isHovered) {
                ofFill();
                ofSetColor(0, 255, 255, 80);
                ofDrawRectangle(dropdownPos.x, itemY, dropW, itemH);
            }
            
            ofSetColor(255);
            ofDrawBitmapString(dropdownOptions[i], dropdownPos.x + 10, itemY + 16);
        }
        ofPopStyle();
    }
    
    ofPopStyle(); // Pop the first style pushed at the top of draw()
}

void NodeGui::drawConnections() {
    ofPushStyle();
    for (auto& pair : nodeGraph->getNodes()) {
        auto dstNode = pair.second;
        float dstSpacing = (dstNode->size.y - 30.0f) / (dstNode->inputs.size() + 1);
        
        for (size_t i = 0; i < dstNode->inputs.size(); i++) {
            auto& pin = dstNode->inputs[i];
            if (!pin.connectedNodeId.empty()) {
                auto srcNode = nodeGraph->getNode(pin.connectedNodeId);
                if (srcNode) {
                    float srcSpacing = (srcNode->size.y - 30.0f) / (srcNode->outputs.size() + 1);
                    float srcX = srcNode->pos.x + srcNode->size.x;
                    float srcY = srcNode->pos.y + 30.0f;
                    
                    int srcPinIndex = 0;
                    for (size_t j = 0; j < srcNode->outputs.size(); j++) {
                        if (srcNode->outputs[j].name == pin.connectedPinName) {
                            srcPinIndex = j;
                            break;
                        }
                    }
                    
                    if (!srcNode->collapsed) {
                        float srcSpacing = (srcNode->size.y - 30.0f) / (srcNode->outputs.size() + 1);
                        srcY += (srcPinIndex + 1) * srcSpacing;
                    } else {
                        srcY -= 15.0f; // Center of header
                    }
                    
                    float dstX = dstNode->pos.x;
                    float dstY = dstNode->pos.y + 30.0f;
                    
                    if (!dstNode->collapsed) {
                        dstY += (i + 1) * dstSpacing;
                    } else {
                        dstY -= 15.0f; // Center of header
                    }
                    
                    ofColor col = getPinTypeColor(pin.type);
                    float dx = std::max(40.0f, std::abs(dstX - srcX) * 0.5f);
                    
                    ofNoFill();
                    
                    // Glow line pass 1
                    ofSetLineWidth(5);
                    ofSetColor(col.r, col.g, col.b, 40);
                    ofDrawBezier(srcX, srcY, srcX + dx, srcY, dstX - dx, dstY, dstX, dstY);
                    
                    // Glow line pass 2
                    ofSetLineWidth(3);
                    ofSetColor(col.r, col.g, col.b, 140);
                    ofDrawBezier(srcX, srcY, srcX + dx, srcY, dstX - dx, dstY, dstX, dstY);
                    
                    // Bright core pass 3
                    ofSetLineWidth(1.5);
                    ofSetColor(255, 255, 255, 220);
                    ofDrawBezier(srcX, srcY, srcX + dx, srcY, dstX - dx, dstY, dstX, dstY);
                    
                    ofFill();
                }
            }
        }
    }
    
    // Draw dragging connection line
    if (bDraggingConnection) {
        ofColor col = getPinTypeColor(dragPinType);
        float srcX = dragStartPos.x;
        float srcY = dragStartPos.y;
        float dstX = dragCurrentPos.x;
        float dstY = dragCurrentPos.y;
        
        if (dragSourceIsInput) {
            std::swap(srcX, dstX);
            std::swap(srcY, dstY);
        }
        
        float dx = std::max(40.0f, std::abs(dstX - srcX) * 0.5f);
        
        ofNoFill();
        
        ofSetLineWidth(4);
        ofSetColor(col.r, col.g, col.b, 90);
        ofDrawBezier(srcX, srcY, srcX + dx, srcY, dstX - dx, dstY, dstX, dstY);
        
        ofSetLineWidth(2);
        ofSetColor(col.r, col.g, col.b, 240);
        ofDrawBezier(srcX, srcY, srcX + dx, srcY, dstX - dx, dstY, dstX, dstY);
        
        ofFill();
    }
    ofPopStyle();
}

void NodeGui::drawSettingsPanel() {
    auto node = nodeGraph->getNode(selectedNodeId);
    if (!node) return;
    
    ofRectangle panelRect = getSidebarRect();
    
    ofPushStyle();
    
    // Background Frame
    ofFill();
    ofSetColor(18, 18, 24, 250);
    ofDrawRectangle(panelRect);
    
    // Border
    ofNoFill();
    ofSetLineWidth(2);
    ofSetColor(0, 255, 255);
    ofDrawRectangle(panelRect);
    
    // Title Area
    ofFill();
    ofSetColor(28, 28, 38);
    ofDrawRectangle(panelRect.x, panelRect.y, panelRect.width, 35);
    
    ofSetLineWidth(2);
    ofSetColor(255, 0, 128); // Neon pink divider line
    ofDrawLine(panelRect.x, panelRect.y + 35, panelRect.x + panelRect.width, panelRect.y + 35);
    
    // Node Info Text
    ofSetColor(255);
    ofDrawBitmapString("SETTINGS: " + node->id, panelRect.x + 15, panelRect.y + 22);
    
    ofSetColor(150, 150, 160);
    ofDrawBitmapString("Class: " + node->typeName, panelRect.x + 15, panelRect.y + 60);
    
    // Checkbox toggle state
    float cbX = panelRect.x + 15;
    float cbY = panelRect.y + 80;
    float cbSize = 15;
    
    ofNoFill();
    ofSetLineWidth(1.5);
    ofSetColor(255);
    ofDrawRectangle(cbX, cbY, cbSize, cbSize);
    if (node->active) {
        ofFill();
        ofSetColor(0, 255, 255);
        ofDrawRectangle(cbX + 3, cbY + 3, cbSize - 6, cbSize - 6);
    }
    ofSetColor(255);
    ofDrawBitmapString("Process Node Active", cbX + 25, cbY + 12);
    
    // Draw sliders for float/int input pins. Compact rows plus scrolling:
    // plugin nodes publish 20+ parameters, which overran the panel entirely
    // at the old 65px per row.
    float startY = panelRect.y + kParamsTop - sidebarScroll;
    float clipTop = panelRect.y + kParamsTop - kParamRowH;
    float clipBottom = panelRect.y + panelRect.height - 55.0f;
    float rowY = startY;

    for (auto& pin : node->inputs) {
        if (pin.type == PinType::FLOAT || pin.type == PinType::INT) {
            float py = rowY;
            rowY += pin.isToggle ? kToggleRowH : kParamRowH;

            // Skip rows scrolled out of view
            if (py < clipTop || py > clipBottom) continue;

            // Bool parameters draw as a one-line toggle instead of a slider
            if (pin.isToggle) {
                bool on = (pin.intVal != 0);
                float bx = panelRect.x + 15;
                float by = py + 2;
                float bs = 13.0f;
                ofFill();
                ofSetColor(on ? ofColor(255, 0, 128) : ofColor(40, 40, 50));
                ofDrawRectangle(bx, by, bs, bs);
                ofNoFill();
                ofSetLineWidth(1);
                ofSetColor(120, 120, 130);
                ofDrawRectangle(bx, by, bs, bs);
                ofFill();
                ofSetColor(on ? 255 : 150);
                ofDrawBitmapString(pin.name, bx + bs + 8, by + 11);

                if (!pin.connectedNodeId.empty() || !pin.dataSourceName.empty()) {
                    ofSetColor(0, 255, 255);
                    ofDrawBitmapString("~", panelRect.x + panelRect.width - 24, by + 11);
                }
                continue;
            }

            ofSetColor(255);
            std::string valStr = (pin.type == PinType::FLOAT) ? ofToString(pin.floatVal, 2) : ofToString(pin.intVal);
            if (pin.name == "blendMode" || pin.name == "Blend Mode") {
                static const std::vector<std::string> modeNames = {
                    "Alpha", "Add", "Screen", "Multiply", "Subtract"
                };
                int modeIdx = ofClamp(pin.intVal, 0, (int)modeNames.size() - 1);
                ofDrawBitmapString(pin.name + ": " + modeNames[modeIdx] + " (" + ofToString(pin.intVal) + ")", panelRect.x + 15, py + 10);
            } else {
                ofDrawBitmapString(pin.name + " (" + valStr + ")", panelRect.x + 15, py + 10);
            }

            float sx = panelRect.x + 15;
            float sy = py + 16;
            float sw = panelRect.width - 30;
            float sh = kSliderH;

            // Slider Background
            ofFill();
            ofSetColor(40, 40, 50);
            ofDrawRectangle(sx, sy, sw, sh);
            
            // Slider Fill
            float minVal = pin.minVal, maxVal = pin.maxVal;
            
            float val = (pin.type == PinType::FLOAT) ? pin.floatVal : (float)pin.intVal;
            float pct = ofMap(val, minVal, maxVal, 0.0f, 1.0f, true);
            
            ofSetColor(255, 0, 128); // Neon pink
            ofDrawRectangle(sx, sy, sw * pct, sh);
            
            // Slider Outline
            ofNoFill();
            ofSetLineWidth(1);
            if (bDraggingSlider && draggingParamName == pin.name) {
                ofSetColor(0, 255, 255); // Neon Cyan hover/active
            } else {
                ofSetColor(120, 120, 130);
            }
            ofDrawRectangle(sx, sy, sw, sh);
            
            // Cover slider if connection overrides it
            if (!pin.connectedNodeId.empty() || !pin.dataSourceName.empty()) {
                ofFill();
                ofSetColor(15, 15, 22, 210);
                ofDrawRectangle(sx, py, sw, kParamRowH - 6.0f);
                ofSetColor(0, 255, 255);

                std::string driver = !pin.dataSourceName.empty() ? pin.dataSourceName : pin.connectedNodeId;
                ofDrawBitmapString("[DRIVEN BY: " + driver + "]", sx + 6, py + 18);
            }
            
        }
    }

    // Total height of the parameter list, used to bound scrolling
    sidebarContentH = rowY - startY;

    // Scroll indicator when the list overflows the panel
    float viewH = panelRect.height - kParamsTop - 20.0f;
    if (sidebarContentH > viewH) {
        float trackX = panelRect.x + panelRect.width - 6.0f;
        float trackY = panelRect.y + kParamsTop;
        ofFill();
        ofSetColor(40, 40, 50);
        ofDrawRectangle(trackX, trackY, 4, viewH);
        float thumbH = std::max(20.0f, viewH * (viewH / sidebarContentH));
        float maxScroll = sidebarContentH - viewH;
        float thumbY = trackY + (maxScroll > 0 ? (sidebarScroll / maxScroll) * (viewH - thumbH) : 0.0f);
        ofSetColor(255, 0, 128);
        ofDrawRectangle(trackX, thumbY, 4, thumbH);
    }

    // Help tips
    ofSetColor(100, 100, 110);
    ofDrawBitmapString("Scroll to see more params", panelRect.x + 15, panelRect.y + panelRect.height - 45);

    ofPopStyle();
}

void NodeGui::getParamRange(const std::string& name, float& minVal, float& maxVal) {
    if (name == "scale") {
        minVal = 0.8f;
        maxVal = 1.2f;
    } else if (name == "rotate") {
        minVal = -180.0f;
        maxVal = 180.0f;
    } else if (name == "offsetX" || name == "offsetY") {
        minVal = -500.0f;
        maxVal = 500.0f;
    } else if (name == "decay") {
        minVal = 0.0f;
        maxVal = 1.0f;
    } else {
        minVal = 0.0f;
        maxVal = 1.0f;
    }
}

ActivePinInfo NodeGui::getPinAtMouse(float mx, float my) {
    float hitRadius = 12.0f;
    for (auto& pair : nodeGraph->getNodes()) {
        auto node = pair.second;
        
        // Input Pins
        float inputSpacing = (node->size.y - 30.0f) / (node->inputs.size() + 1);
        for (size_t i = 0; i < node->inputs.size(); i++) {
            float px = node->pos.x;
            float py = node->pos.y + 30.0f + (i + 1) * inputSpacing;
            if (ofVec2f(mx, my).distance(ofVec2f(px, py)) <= hitRadius) {
                return {node->id, node->inputs[i].name, true, ofVec2f(px, py), node->inputs[i].type};
            }
        }
        
        // Output Pins
        float outputSpacing = (node->size.y - 30.0f) / (node->outputs.size() + 1);
        for (size_t i = 0; i < node->outputs.size(); i++) {
            float px = node->pos.x + node->size.x;
            float py = node->pos.y + 30.0f + (i + 1) * outputSpacing;
            if (ofVec2f(mx, my).distance(ofVec2f(px, py)) <= hitRadius) {
                return {node->id, node->outputs[i].name, false, ofVec2f(px, py), node->outputs[i].type};
            }
        }
    }
    return {"", "", false, ofVec2f(0, 0), PinType::FLOAT};
}

std::string NodeGui::getNodeIdAtMouse(float mx, float my) {
    for (auto& pair : nodeGraph->getNodes()) {
        auto node = pair.second;
        if (mx >= node->pos.x && mx <= node->pos.x + node->size.x &&
            my >= node->pos.y && my <= node->pos.y + node->size.y) {
            return node->id;
        }
    }
    return "";
}

ofColor NodeGui::getPinTypeColor(PinType type) {
    switch(type) {
        case PinType::TEXTURE: return ofColor(0, 255, 255);   // Cyan
        case PinType::FLOAT:   return ofColor(255, 0, 128);   // Pink
        case PinType::INT:     return ofColor(255, 255, 0);   // Yellow
        case PinType::VEC2:    return ofColor(0, 255, 128);   // Neon Green
        case PinType::VEC3:    return ofColor(255, 128, 0);   // Orange
        case PinType::COLOR:   return ofColor(255, 255, 255); // White
        default:               return ofColor(200);
    }
}

void NodeGui::mousePressed(int x, int y, int button) {
    if (!active || !nodeGraph) return;

    if (getSaveBtnRect().inside(x, y)) {
        nodeGraph->saveToJSON("graph_save.json");
        return;
    }

    if (bDropdownOpen) {
        float dropW = 150;
        float itemH = 25;
        float dropH = dropdownOptions.size() * itemH;
        
        if (x >= dropdownPos.x && x <= dropdownPos.x + dropW && y >= dropdownPos.y && y <= dropdownPos.y + dropH) {
            int selectedIdx = (y - dropdownPos.y) / itemH;
            if (selectedIdx >= 0 && selectedIdx < dropdownOptions.size()) {
                auto node = nodeGraph->getNode(selectedNodeId);
                if (node) {
                    for (auto& pin : node->inputs) {
                        if (pin.name == dropdownTargetPin) {
                            if (selectedIdx == 0) pin.dataSourceName = ""; // "None"
                            else pin.dataSourceName = dropdownOptions[selectedIdx];
                            break;
                        }
                    }
                }
            }
        }
        bDropdownOpen = false; // Close dropdown regardless
        return; // Consume click
    }

    // 0a. Max node height slider
    {
        ofRectangle sr = getMaxSizeSliderRect();
        if (sr.inside(x, y)) {
            bDraggingMaxSize = true;
            float pct = ofClamp((x - sr.x) / sr.width, 0.0f, 1.0f);
            maxNodeHeight = 60.0f + pct * (600.0f - 60.0f);
            return;
        }
    }

    // 0b. Grab the sidebar by its title bar so it can be moved off nodes
    {
        ofRectangle panel = getSidebarRect();
        ofRectangle titleBar(panel.x, panel.y, panel.width, 35.0f);
        if (titleBar.inside(x, y)) {
            bDraggingSidebar = true;
            sidebarDragOffset = ofVec2f(x, y) - ofVec2f(panel.x, panel.y);
            return;
        }
    }

    // 1. Check interaction inside sidebar settings panel
    if (!selectedNodeId.empty()) {
        ofRectangle panelRect = getSidebarRect();
        if (panelRect.inside(x, y)) {
            auto node = nodeGraph->getNode(selectedNodeId);
            if (node) {
                // Active checkbox click
                float cbX = panelRect.x + 15;
                float cbY = panelRect.y + 80;
                float cbSize = 15;
                if (x >= cbX && x <= cbX + cbSize && y >= cbY && y <= cbY + cbSize) {
                    node->active = !node->active;
                    return;
                }
                
                // Sliders click - must mirror drawSettingsPanel()'s row math
                float startY = panelRect.y + kParamsTop - sidebarScroll;
                float clipTop = panelRect.y + kParamsTop - kParamRowH;
                float clipBottom = panelRect.y + panelRect.height - 55.0f;
                float rowY = startY;
                for (auto& pin : node->inputs) {
                    if (pin.type == PinType::FLOAT || pin.type == PinType::INT) {
                        float py = rowY;
                        rowY += pin.isToggle ? kToggleRowH : kParamRowH;
                        if (py < clipTop || py > clipBottom) continue;

                        // Toggle: click anywhere on the row flips it
                        if (pin.isToggle) {
                            if (button == 0 && pin.connectedNodeId.empty() && pin.dataSourceName.empty() &&
                                y >= py && y <= py + kToggleRowH) {
                                pin.intVal = (pin.intVal != 0) ? 0 : 1;
                                pin.floatVal = (float)pin.intVal;
                                return;
                            }
                            continue;
                        }

                        float sx = panelRect.x + 15;
                        float sy = py + 16;
                        float sw = panelRect.width - 30;
                        float sh = kSliderH;

                        // Right-click on slider to open dropdown
                        if (button == 2 && x >= sx && x <= sx + sw && y >= py && y <= sy + sh + 4) {
                            bDropdownOpen = true;
                            dropdownPos.set(x, y);
                            dropdownTargetPin = pin.name;
                            dropdownOptions = DataPool::getInstance().getAvailableFloatSources();
                            dropdownOptions.insert(dropdownOptions.begin(), "None (Manual)");
                            return;
                        }
                        
                        if (pin.connectedNodeId.empty() && pin.dataSourceName.empty() && button == 0) {
                            if (x >= sx && x <= sx + sw && y >= sy && y <= sy + sh) {
                                bDraggingSlider = true;
                                draggingParamName = pin.name;
                                float minVal = pin.minVal, maxVal = pin.maxVal;
                                float pct = ofClamp((x - sx) / sw, 0.0f, 1.0f);
                                float newVal = minVal + pct * (maxVal - minVal);
                                if (pin.type == PinType::FLOAT) {
                                    pin.floatVal = newVal;
                                } else {
                                    pin.intVal = (int)std::round(newVal);
                                }
                                return;
                            }
                        }
                    }
                }
            }
            return; // Absorbed click in sidebar panel
        }
    }
    
    // 2. Check interaction with sockets/pins
    ActivePinInfo clickedPin = getPinAtMouse(x, y);
    if (!clickedPin.nodeId.empty()) {
        if (clickedPin.isInput) {
            // Click input breaks connection
            nodeGraph->disconnect(clickedPin.nodeId, clickedPin.pinName);
        } else {
            // Drag connection starts from output socket
            bDraggingConnection = true;
            dragSourceNodeId = clickedPin.nodeId;
            dragSourcePinName = clickedPin.pinName;
            dragSourceIsInput = false;
            dragPinType = clickedPin.type;
            dragStartPos = clickedPin.pos;
            dragCurrentPos = clickedPin.pos;
        }
        return;
    }
    
    // 3. Check interaction with node boxes
    std::string clickedNodeId = getNodeIdAtMouse(x, y);
    if (!clickedNodeId.empty()) {
        selectedNodeId = clickedNodeId;
        auto node = nodeGraph->getNode(selectedNodeId);
        if (node) {
            bDraggingNode = true;
            dragOffset = ofVec2f(x, y) - node->pos;
            
            // Double Click Detection
            uint64_t now = ofGetElapsedTimeMillis();
            if (now - lastClickTime < 300 && lastClickedNodeId == clickedNodeId) {
                bool onHeader = (y <= node->pos.y + kNodeHeaderH);
                if (onHeader) {
                    // Collapse/expand to the header bar. resizeNodesToPins()
                    // applies the new height on the next update().
                    node->collapsed = !node->collapsed;
                    bDraggingNode = false;
                } else {
                    if (onNodeDoubleClicked) {
                        onNodeDoubleClicked(node);
                    }
                    ofNotifyEvent(nodeDoubleClickedEvent, node);
                }
            }
            lastClickTime = now;
            lastClickedNodeId = clickedNodeId;
        }
    } else {
        // Clicked workspace background, deselect
        selectedNodeId = "";
    }
}

void NodeGui::mouseDragged(int x, int y, int button) {
    if (!active || !nodeGraph) return;

    // 0a. Max node height slider
    if (bDraggingMaxSize) {
        ofRectangle sr = getMaxSizeSliderRect();
        float pct = ofClamp((x - sr.x) / sr.width, 0.0f, 1.0f);
        maxNodeHeight = 60.0f + pct * (600.0f - 60.0f);
        return;
    }

    // 0b. Move the settings sidebar
    if (bDraggingSidebar) {
        ofVec2f base(area.x + area.width + 20, area.y);
        ofVec2f wanted = ofVec2f(x, y) - sidebarDragOffset;
        sidebarOffset = wanted - base;
        // Keep at least part of the title bar on screen
        sidebarOffset.x = ofClamp(sidebarOffset.x, -base.x, ofGetWidth() - base.x - 60.0f);
        sidebarOffset.y = ofClamp(sidebarOffset.y, -base.y + 60.0f, ofGetHeight() - base.y - 60.0f);
        return;
    }

    // 1. Drag Settings Sliders
    if (bDraggingSlider && !selectedNodeId.empty()) {
        auto node = nodeGraph->getNode(selectedNodeId);
        if (node) {
            ofRectangle panelRect = getSidebarRect();
            for (auto& pin : node->inputs) {
                if (pin.type == PinType::FLOAT || pin.type == PinType::INT) {
                    if (pin.name == draggingParamName && pin.connectedNodeId.empty()) {
                        float sx = panelRect.x + 15;
                        float sw = panelRect.width - 30;
                        float minVal = pin.minVal, maxVal = pin.maxVal;
                        float pct = ofClamp((x - sx) / sw, 0.0f, 1.0f);
                        float newVal = minVal + pct * (maxVal - minVal);
                        if (pin.type == PinType::FLOAT) {
                            pin.floatVal = newVal;
                        } else {
                            pin.intVal = (int)std::round(newVal);
                        }
                        break;
                    }
                }
            }
        }
        return;
    }
    
    // 2. Drag Node
    if (bDraggingNode && !selectedNodeId.empty()) {
        auto node = nodeGraph->getNode(selectedNodeId);
        if (node) {
            node->pos = ofVec2f(x, y) - dragOffset;
            
            // Constrain within workspace area bounds. Guard the max against
            // the min: a tall node (many parameter pins) can be as tall as the
            // workspace, which would otherwise invert the clamp range.
            float maxX = std::max(area.x + 10.0f, area.x + area.width - node->size.x - 10.0f);
            float maxY = std::max(area.y + 10.0f, area.y + area.height - node->size.y - 10.0f);
            node->pos.x = ofClamp(node->pos.x, area.x + 10, maxX);
            node->pos.y = ofClamp(node->pos.y, area.y + 10, maxY);
        }
        return;
    }
    
    // 3. Drag Connection line
    if (bDraggingConnection) {
        dragCurrentPos.set(x, y);
    }
}

void NodeGui::mouseReleased(int x, int y, int button) {
    if (!active || !nodeGraph) return;

    bDraggingMaxSize = false;
    bDraggingSidebar = false;

    // 1. Release Connection line
    if (bDraggingConnection) {
        ActivePinInfo releasePin = getPinAtMouse(x, y);
        // Eligible destination: must be input, must be a different node, must match pin type
        if (!releasePin.nodeId.empty() && releasePin.isInput && releasePin.nodeId != dragSourceNodeId && releasePin.type == dragPinType) {
            nodeGraph->connect(dragSourceNodeId, dragSourcePinName, releasePin.nodeId, releasePin.pinName);
        }
        bDraggingConnection = false;
    }
    
    // Reset other dragging states
    bDraggingNode = false;
    bDraggingSlider = false;
}

void NodeGui::keyPressed(int key) {
    if (key == 'g' || key == 'G') {
        active = !active;
    }
}

void NodeGui::autoLayout() {
    if (!nodeGraph) return;
    
    int generalCount = 0;
    for (auto& pair : nodeGraph->getNodes()) {
        auto node = pair.second;
        if (node->id == "cam") {
            node->pos.set(area.x + 40, area.y + 40);
        } else if (node->id == "video") {
            node->pos.set(area.x + 40, area.y + 200);
        } else if (node->id == "syphon") {
            node->pos.set(area.x + 40, area.y + 360);
        } else if (node->id == "glsl") {
            node->pos.set(area.x + 270, area.y + 50);
        } else if (node->id == "feedback") {
            node->pos.set(area.x + 270, area.y + 280);
        } else if (node->id == "fx") {
            node->pos.set(area.x + 500, area.y + 160);
        } else if (node->id == "output") {
            node->pos.set(area.x + 730, area.y + 160);
        } else {
            node->pos.set(area.x + 960 + (generalCount % 2) * 210, area.y + 40 + (generalCount / 2) * 180);
            generalCount++;
        }
    }
}
