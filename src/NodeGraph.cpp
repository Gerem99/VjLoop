#include "NodeGraph.h"
#include "DataPool.h"
#include <chrono>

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
        
        auto start = std::chrono::high_resolution_clock::now();
        
        node->update();
        node->draw();
        
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<float, std::milli> duration = end - start;
        node->lastExecutionTimeMs = duration.count();
    }
}

void NodeGraph::saveToJSON(const std::string& path) {
    ofJson j;
    
    ofJson nodesJson = ofJson::array();
    for (auto& pair : nodes) {
        auto node = pair.second;
        ofJson nodeJson;
        nodeJson["id"] = node->id;
        nodeJson["x"] = node->pos.x;
        nodeJson["y"] = node->pos.y;
        
        ofJson paramsJson = ofJson::array();
        for (auto& pin : node->inputs) {
            if (pin.type == PinType::FLOAT) {
                paramsJson.push_back({{"name", pin.name}, {"val", pin.floatVal}, {"type", "float"}});
            } else if (pin.type == PinType::INT) {
                paramsJson.push_back({{"name", pin.name}, {"val", pin.intVal}, {"type", "int"}});
            } else if (pin.type == PinType::COLOR) {
                paramsJson.push_back({{"name", pin.name}, {"r", pin.colorVal.r}, {"g", pin.colorVal.g}, {"b", pin.colorVal.b}, {"a", pin.colorVal.a}, {"type", "color"}});
            }
        }
        nodeJson["params"] = paramsJson;
        nodesJson.push_back(nodeJson);
    }
    j["nodes"] = nodesJson;
    
    ofJson connsJson = ofJson::array();
    for (auto& pair : nodes) {
        for (auto& pin : pair.second->inputs) {
            if (!pin.connectedNodeId.empty()) {
                ofJson conn;
                conn["srcNode"] = pin.connectedNodeId;
                conn["srcPin"] = pin.connectedPinName;
                conn["dstNode"] = pair.second->id;
                conn["dstPin"] = pin.name;
                connsJson.push_back(conn);
            }
            if (!pin.dataSourceName.empty()) {
                ofJson ds;
                ds["dstNode"] = pair.second->id;
                ds["dstPin"] = pin.name;
                ds["source"] = pin.dataSourceName;
                connsJson.push_back(ds);
            }
        }
    }
    j["connections"] = connsJson;
    
    ofSaveJson(path, j);
    ofLogNotice("NodeGraph") << "Saved graph to " << path;
}

void NodeGraph::loadFromJSON(const std::string& path) {
    ofFile file(path);
    if (!file.exists()) return;
    
    ofJson j = ofLoadJson(path);
    if (j.empty()) return;
    
    clearConnections();
    
    if (j.contains("nodes")) {
        for (auto& nj : j["nodes"]) {
            std::string id = nj["id"];
            auto node = getNode(id);
            if (node) {
                node->pos.x = nj["x"];
                node->pos.y = nj["y"];
                
                if (nj.contains("params")) {
                    for (auto& pj : nj["params"]) {
                        std::string name = pj["name"];
                        std::string type = pj["type"];
                        auto pin = node->getInputPin(name);
                        if (pin) {
                            if (type == "float") pin->floatVal = pj["val"];
                            else if (type == "int") pin->intVal = pj["val"];
                            else if (type == "color") pin->colorVal = ofColor(pj["r"], pj["g"], pj["b"], pj["a"]);
                        }
                    }
                }
            }
        }
    }
    
    if (j.contains("connections")) {
        for (auto& cj : j["connections"]) {
            if (cj.contains("srcNode")) {
                connect(cj["srcNode"], cj["srcPin"], cj["dstNode"], cj["dstPin"]);
            } else if (cj.contains("source")) {
                auto dstNode = getNode(cj["dstNode"]);
                if (dstNode) {
                    auto pin = dstNode->getInputPin(cj["dstPin"]);
                    if (pin) pin->dataSourceName = cj["source"];
                }
            }
        }
    }
    
    ofLogNotice("NodeGraph") << "Loaded graph from " << path;
}
