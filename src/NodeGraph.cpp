#include "NodeGraph.h"
#include "DataPool.h"

NodeGraph::NodeGraph() {}
NodeGraph::~NodeGraph() {}

void NodeGraph::setup(int width, int height) {
    canvasWidth = width;
    canvasHeight = height;
}

void NodeGraph::addNode(std::shared_ptr<Node> node) {
    if (node) {
        nodes[node->id] = node;
        node->setup(canvasWidth, canvasHeight);
        sortNodesTopologically();
    }
}

std::shared_ptr<Node> NodeGraph::getNode(const std::string& id) {
    auto it = nodes.find(id);
    if (it != nodes.end()) return it->second;
    return nullptr;
}

void NodeGraph::removeNode(const std::string& id) {
    for (auto& pair : nodes) {
        for (auto& pin : pair.second->inputs) {
            if (pin.connectedNodeId == id) {
                pin.connectedNodeId = "";
                pin.connectedPinName = "";
                pin.textureVal = nullptr;
            }
        }
    }
    nodes.erase(id);
    sortNodesTopologically();
}

bool NodeGraph::connect(const std::string& srcNodeId, const std::string& srcPinName, const std::string& dstNodeId, const std::string& dstPinName) {
    auto srcNode = getNode(srcNodeId);
    auto dstNode = getNode(dstNodeId);
    if (!srcNode || !dstNode) return false;
    
    auto srcPin = srcNode->getOutputPin(srcPinName);
    auto dstPin = dstNode->getInputPin(dstPinName);
    if (!srcPin || !dstPin) return false;
    
    // Connect mapping
    dstPin->connectedNodeId = srcNodeId;
    dstPin->connectedPinName = srcPinName;
    
    sortNodesTopologically();
    return true;
}

bool NodeGraph::disconnect(const std::string& dstNodeId, const std::string& dstPinName) {
    auto dstNode = getNode(dstNodeId);
    if (!dstNode) return false;
    
    auto dstPin = dstNode->getInputPin(dstPinName);
    if (!dstPin) return false;
    
    dstPin->connectedNodeId = "";
    dstPin->connectedPinName = "";
    dstPin->textureVal = nullptr;
    
    sortNodesTopologically();
    return true;
}

void NodeGraph::clearConnections() {
    for (auto& pair : nodes) {
        for (auto& pin : pair.second->inputs) {
            pin.connectedNodeId = "";
            pin.connectedPinName = "";
            pin.textureVal = nullptr;
        }
    }
    sortNodesTopologically();
}

void NodeGraph::updatePinValues(std::shared_ptr<Node>& node) {
    for (auto& pin : node->inputs) {
        // 1. Pull from physical node connections
        if (!pin.connectedNodeId.empty()) {
            auto srcNode = getNode(pin.connectedNodeId);
            if (srcNode) {
                auto srcPin = srcNode->getOutputPin(pin.connectedPinName);
                if (srcPin) {
                    pin.floatVal = srcPin->floatVal;
                    pin.intVal = srcPin->intVal;
                    pin.vec2Val = srcPin->vec2Val;
                    pin.vec3Val = srcPin->vec3Val;
                    pin.colorVal = srcPin->colorVal;
                    pin.textureVal = srcPin->textureVal;
                }
            }
        }
        // 2. Pull from global Data Pool (VDMX style routing)
        else if (!pin.dataSourceName.empty()) {
            if (pin.type == PinType::FLOAT || pin.type == PinType::INT) {
                float val = DataPool::getInstance().getFloat(pin.dataSourceName, pin.floatVal);
                if (pin.type == PinType::FLOAT) pin.floatVal = val;
                if (pin.type == PinType::INT) pin.intVal = (int)val;
            }
        }
    }
}

// DFS topological sort with cycle detection
static void dfsSort(const std::string& nodeName,
                    std::map<std::string, std::shared_ptr<Node>>& nodes,
                    std::map<std::string, int>& visited,
                    std::vector<std::shared_ptr<Node>>& sortedList) {
    visited[nodeName] = 1; // Visiting
    
    auto node = nodes[nodeName];
    if (node) {
        for (const auto& pin : node->inputs) {
            if (!pin.connectedNodeId.empty()) {
                const std::string& depName = pin.connectedNodeId;
                if (visited[depName] == 0) {
                    dfsSort(depName, nodes, visited, sortedList);
                }
            }
        }
    }
    
    visited[nodeName] = 2; // Visited
    sortedList.push_back(node);
}

void NodeGraph::sortNodesTopologically() {
    sortedNodes.clear();
    std::map<std::string, int> visited;
    for (const auto& pair : nodes) {
        visited[pair.first] = 0;
    }
    
    for (const auto& pair : nodes) {
        if (visited[pair.first] == 0) {
            dfsSort(pair.first, nodes, visited, sortedNodes);
        }
    }
}

void NodeGraph::update() {
    // Pull each node's inputs immediately before it runs, in topological
    // order, so downstream nodes see this frame's output instead of last
    // frame's (a global pre-pass would read every pin one tick stale).
    for (auto& node : sortedNodes) {
        updatePinValues(node);
        node->update();
        node->draw();
    }
}
