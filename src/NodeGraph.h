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
    
    bool connect(const std::string& srcNodeId, const std::string& srcPinName, const std::string& dstNodeId, const std::string& dstPinName);
    bool disconnect(const std::string& dstNodeId, const std::string& dstPinName);
    void clearConnections();
    
    std::map<std::string, std::shared_ptr<Node>>& getNodes() { return nodes; }
    std::vector<std::shared_ptr<Node>>& getSortedNodes() { return sortedNodes; }
    
    void sortNodesTopologically();
    void updatePinValues(std::shared_ptr<Node>& node);

private:
    std::map<std::string, std::shared_ptr<Node>> nodes;
    std::vector<std::shared_ptr<Node>> sortedNodes;
    int canvasWidth = 1920;
    int canvasHeight = 1080;
};
