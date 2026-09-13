#pragma once
#include "ofMain.h"
#include "NodeGraph.h"

class LiveConsole {
public:
    LiveConsole();
    ~LiveConsole();
    
    void setup(NodeGraph* graph);
    void update();
    void draw();
    
    void keyPressed(int key);
    
    bool active = false;
    
private:
    NodeGraph* nodeGraph = nullptr;
    
    // Command line buffer
    std::string commandInput = "";
    std::vector<std::string> terminalHistory;
    
    // Recall history
    std::vector<std::string> commandHistory;
    int historyIndex = -1;
    
    // Shader editor buffer
    std::vector<std::string> shaderLines;
    int cursorLine = 0;
    int cursorCol = 0;
    bool editingShader = false; // Toggle focus: false = command line, true = shader editor
    bool isAllSelected = false;
    
    void executeCommand(const std::string& cmd);
    void compileShaderFromEditor();
    void loadShaderToEditor();
    
    // Drawing helper
    void drawSyntaxHighlightedString(const std::string& text, float x, float y);
};
