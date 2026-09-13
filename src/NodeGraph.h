#pragma once
#include "Node.h"
#include <map>
#include <memory>
#include <vector>

class NodeGraph {
public:
    NodeGraph();
    ~NodeGraph();
    
    void setup(int width, int height);
    void update();
    
    void addNode(std::shared_ptr<Node> node);
    std::shared_ptr<Node> getNode(const std::string& id);
    void removeNode(const std::string& id);
    
    void saveToJSON(const std::string& path);
    void loadFromJSON(const std::string& path);
    
    bool connect(const std::string& srcNodeId, const std::string& srcPinName, const std::string& dstNodeId, const std::string& dstPinName);
    bool disconnect(const std::string& dstNodeId, const std::string& dstPinName);
    void clearConnections();
    
    std::map<std::string, std::shared_ptr<Node>>& getNodes() { return nodes; }
    const std::map<std::string, std::shared_ptr<Node>>& getNodes() const { return nodes; }
    std::vector<std::shared_ptr<Node>>& getSortedNodes() { return sortedNodes; }
    
    void sortNodesTopologically();
    void updatePinValues(std::shared_ptr<Node>& node);
    void keyPressed(int key) {
        for (auto& pair : nodes) pair.second->keyPressed(key);
    }
    void keyReleased(int key) {
        for (auto& pair : nodes) pair.second->keyReleased(key);
    }

private:
    std::map<std::string, std::shared_ptr<Node>> nodes;
    std::vector<std::shared_ptr<Node>> sortedNodes;
    int canvasWidth = 1920;
    int canvasHeight = 1080;
};
