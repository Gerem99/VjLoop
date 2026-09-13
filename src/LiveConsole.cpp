#include "LiveConsole.h"
#include "GlslEditorNode.h"
#include "AiNodes.h"
#include <sstream>
#include <algorithm>

static inline std::string trim(std::string s) {
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch) {
        return !std::isspace(ch);
    }));
    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) {
        return !std::isspace(ch);
    }).base(), s.end());
    return s;
}

static std::vector<std::string> split(const std::string& str, char delim) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(str);
    while (std::getline(tokenStream, token, delim)) {
        tokens.push_back(token);
    }
    return tokens;
}

LiveConsole::LiveConsole() {}
LiveConsole::~LiveConsole() {}

void LiveConsole::setup(NodeGraph* graph) {
    nodeGraph = graph;
    active = false;
    editingShader = false;
    
    terminalHistory.push_back("LOOP // LIVE CONSOLE INITIALIZED.");
    terminalHistory.push_back("Type 'help' for available commands.");
    terminalHistory.push_back("Press Ctrl+E to toggle editor focus between terminal and GLSL editor.");
    terminalHistory.push_back("------------------------------------------------------------------");
    
    loadShaderToEditor();
}

void LiveConsole::update() {
    // Keep cursor blinking or other animations
}

void LiveConsole::draw() {
    if (!active) return;
    
    // Transparent brutalist panel
    ofPushStyle();
    ofEnableAlphaBlending();
    ofSetColor(8, 8, 12, 235);
    ofDrawRectangle(0, 0, ofGetWidth(), ofGetHeight());
    
    // Accent border
    ofSetColor(255, 0, 128);
    ofDrawLine(0, 55, ofGetWidth(), 55);
    
    // Header
    ofSetColor(255);
    ofDrawBitmapString("LOOP // INTERACTIVE LIVE CONSOLE & GLSL SANDBOX", 25, 32);
    
    float editorWidth = ofGetWidth() * 0.58f;
    float termWidth = ofGetWidth() * 0.38f;
    float contentY = 80.0f;
    float contentH = ofGetHeight() - 140.0f;
    
    // --- 1. SHADER EDITOR PANEL ---
    ofSetColor(15, 15, 20);
    ofDrawRectangle(20, contentY, editorWidth, contentH);
    ofNoFill();
    ofSetColor(editingShader ? ofColor(0, 255, 255) : ofColor(50, 50, 60));
    ofSetLineWidth(2);
    ofDrawRectangle(20, contentY, editorWidth, contentH);
    ofFill();
    
    ofSetColor(editingShader ? ofColor(255) : ofColor(150));
    ofDrawBitmapString("GLSL EDITOR (CTRL+E to focus | F5 to compile)", 35, contentY - 10);
    
    // Render shader code
    float lineY = contentY + 25.0f;
    for (int i = 0; i < (int)shaderLines.size(); i++) {
        if (lineY > contentY + contentH - 25.0f) break;
        
        // Highlight active line or selection
        if (editingShader && isAllSelected) {
            ofSetColor(0, 100, 255, 60);
            ofDrawRectangle(25, lineY - 12, editorWidth - 10, 16);
        } else if (editingShader && i == cursorLine) {
            ofSetColor(0, 255, 255, 30);
            ofDrawRectangle(25, lineY - 12, editorWidth - 10, 16);
        }
        
        // Line numbers
        ofSetColor(80, 80, 100);
        char lineNum[8];
        sprintf(lineNum, "%3d ", i + 1);
        ofDrawBitmapString(lineNum, 35, lineY);
        
        // Code content
        drawSyntaxHighlightedString(shaderLines[i], 75, lineY);
        
        // Cursor
        if (editingShader && i == cursorLine && (ofGetFrameNum() / 20) % 2 == 0) {
            float cursorX = 75.0f + cursorCol * 8.0f;
            ofSetColor(0, 255, 255);
            ofDrawRectangle(cursorX, lineY - 11, 2, 14);
        }
        
        lineY += 18.0f;
    }
    
    // --- 2. TERMINAL PANEL ---
    float termX = 20.0f + editorWidth + 20.0f;
    ofSetColor(15, 15, 20);
    ofDrawRectangle(termX, contentY, termWidth, contentH);
    ofNoFill();
    ofSetColor(!editingShader ? ofColor(255, 0, 128) : ofColor(50, 50, 60));
    ofDrawRectangle(termX, contentY, termWidth, contentH);
    ofFill();
    
    ofSetColor(!editingShader ? ofColor(255) : ofColor(150));
    ofDrawBitmapString("TERMINAL COMMAND CONSOLE", termX + 15, contentY - 10);
    
    // Render terminal history (bottom-aligned)
    float histY = contentY + contentH - 30.0f;
    int maxLines = (contentH - 40.0f) / 18.0f;
    int startIdx = std::max(0, (int)terminalHistory.size() - maxLines);
    for (int i = (int)terminalHistory.size() - 1; i >= startIdx; i--) {
        if (terminalHistory[i].find("[ERROR]") != std::string::npos) {
            ofSetColor(255, 0, 0);
        } else if (terminalHistory[i].find("[SUCCESS]") != std::string::npos) {
            ofSetColor(0, 255, 0);
        } else {
            ofSetColor(200, 200, 220);
        }
        ofDrawBitmapString(terminalHistory[i], termX + 20, histY);
        histY -= 18.0f;
    }
    
    // --- 3. COMMAND INPUT BAR ---
    float inputY = ofGetHeight() - 45.0f;
    ofSetColor(20, 20, 28);
    ofDrawRectangle(20, inputY, ofGetWidth() - 40, 30);
    ofNoFill();
    ofSetColor(editingShader ? ofColor(50) : ofColor(255, 0, 128));
    ofDrawRectangle(20, inputY, ofGetWidth() - 40, 30);
    ofFill();
    
    ofSetColor(255);
    ofDrawBitmapString("> " + commandInput, 35, inputY + 18);
    
    // Command cursor
    if (!editingShader && (ofGetFrameNum() / 20) % 2 == 0) {
        float cx = 35.0f + (commandInput.length() + 2) * 8.0f;
        ofSetColor(255, 0, 128);
        ofDrawRectangle(cx, inputY + 6, 8, 15);
    }
    
    ofPopStyle();
}

void LiveConsole::keyPressed(int key) {
    if (!active) return;
    
    // Exit console
    if (key == OF_KEY_ESC) {
        active = false;
        return;
    }
    
    // Toggle focus shortcut Ctrl+E (key code 5)
    if (key == 5 || key == 4) { // Ctrl+E or Ctrl+D
        editingShader = !editingShader;
        if (editingShader) {
            loadShaderToEditor();
        }
        return;
    }
    
    // Shader Compile shortcut F5 (key code 344) or F5 key directly
    if (key == OF_KEY_F5) {
        compileShaderFromEditor();
        return;
    }
    
    if (editingShader) {
        // --- SHADER EDITOR CONTROLS ---
        bool isCmd = ofGetKeyPressed(OF_KEY_COMMAND) || ofGetKeyPressed(OF_KEY_CONTROL);
        if (isCmd) {
            if (key == 'a' || key == 'A' || key == 1) {
                isAllSelected = true;
                return;
            } else if (key == 'c' || key == 'C' || key == 3) {
                if (isAllSelected) {
                    std::string allText = "";
                    for (int i = 0; i < (int)shaderLines.size(); i++) {
                        allText += shaderLines[i] + (i < (int)shaderLines.size() - 1 ? "\n" : "");
                    }
                    ofSetClipboardString(allText);
                }
                return;
            } else if (key == 'v' || key == 'V' || key == 22) {
                std::string clip = ofGetClipboardString();
                if (clip.empty()) return;
                
                // Remove \r if present from Windows/Mac clipboards
                clip.erase(std::remove(clip.begin(), clip.end(), '\r'), clip.end());
                
                std::vector<std::string> clipLines;
                std::istringstream iss(clip);
                std::string line;
                while (std::getline(iss, line, '\n')) {
                    clipLines.push_back(line);
                }
                // If it ends with \n, add an empty line to match typical paste behavior
                if (!clip.empty() && clip.back() == '\n') {
                    clipLines.push_back("");
                }
                
                if (isAllSelected || shaderLines.empty()) {
                    shaderLines = clipLines;
                    if (shaderLines.empty()) shaderLines.push_back("");
                    cursorLine = (int)shaderLines.size() - 1;
                    cursorCol = (int)shaderLines[cursorLine].length();
                    isAllSelected = false;
                } else {
                    if (!clipLines.empty()) {
                        std::string left = shaderLines[cursorLine].substr(0, cursorCol);
                        std::string right = shaderLines[cursorLine].substr(cursorCol);
                        
                        shaderLines[cursorLine] = left + clipLines[0];
                        if (clipLines.size() == 1) {
                            cursorCol += (int)clipLines[0].length();
                        } else {
                            for (size_t i = 1; i < clipLines.size() - 1; i++) {
                                shaderLines.insert(shaderLines.begin() + cursorLine + i, clipLines[i]);
                            }
                            shaderLines.insert(shaderLines.begin() + cursorLine + clipLines.size() - 1, clipLines.back() + right);
                            cursorLine += (int)clipLines.size() - 1;
                            cursorCol = (int)clipLines.back().length();
                        }
                    }
                }
                return;
            }
        }
        
        // Handle deselection and clearing on typing
        if (isAllSelected) {
            if (key == OF_KEY_BACKSPACE || key == OF_KEY_RETURN || (key >= 32 && key < 127)) {
                shaderLines.clear();
                shaderLines.push_back("");
                cursorLine = 0;
                cursorCol = 0;
            }
            isAllSelected = false; // Deselect on any key press
            if (key == OF_KEY_BACKSPACE) return; // Already cleared, prevent deleting previous line
        }

        if (key == OF_KEY_UP) {
            if (cursorLine > 0) {
                cursorLine--;
                cursorCol = std::min(cursorCol, (int)shaderLines[cursorLine].length());
            }
        }
        else if (key == OF_KEY_DOWN) {
            if (cursorLine < (int)shaderLines.size() - 1) {
                cursorLine++;
                cursorCol = std::min(cursorCol, (int)shaderLines[cursorLine].length());
            }
        }
        else if (key == OF_KEY_LEFT) {
            if (cursorCol > 0) {
                cursorCol--;
            } else if (cursorLine > 0) {
                cursorLine--;
                cursorCol = (int)shaderLines[cursorLine].length();
            }
        }
        else if (key == OF_KEY_RIGHT) {
            if (cursorCol < (int)shaderLines[cursorLine].length()) {
                cursorCol++;
            } else if (cursorLine < (int)shaderLines.size() - 1) {
                cursorLine++;
                cursorCol = 0;
            }
        }
        else if (key == OF_KEY_BACKSPACE) {
            if (cursorCol > 0) {
                shaderLines[cursorLine].erase(cursorCol - 1, 1);
                cursorCol--;
            } else if (cursorLine > 0) {
                // Merge lines
                cursorCol = (int)shaderLines[cursorLine - 1].length();
                shaderLines[cursorLine - 1] += shaderLines[cursorLine];
                shaderLines.erase(shaderLines.begin() + cursorLine);
                cursorLine--;
            }
        }
        else if (key == OF_KEY_RETURN) {
            // Split line
            std::string left = shaderLines[cursorLine].substr(0, cursorCol);
            std::string right = shaderLines[cursorLine].substr(cursorCol);
            shaderLines[cursorLine] = left;
            shaderLines.insert(shaderLines.begin() + cursorLine + 1, right);
            cursorLine++;
            cursorCol = 0;
        }
        else if (key >= 32 && key < 127) {
            // Standard typing
            char c = (char)key;
            shaderLines[cursorLine].insert(cursorCol, 1, c);
            cursorCol++;
        }
    } else {
        // --- TERMINAL COMMAND CONTROLS ---
        if (key == OF_KEY_BACKSPACE) {
            if (!commandInput.empty()) {
                commandInput.pop_back();
            }
        }
        else if (key == OF_KEY_UP) {
            if (!commandHistory.empty()) {
                if (historyIndex == -1) {
                    historyIndex = (int)commandHistory.size() - 1;
                } else if (historyIndex > 0) {
                    historyIndex--;
                }
                if (historyIndex >= 0 && historyIndex < commandHistory.size()) {
                    commandInput = commandHistory[historyIndex];
                }
            }
        }
        else if (key == OF_KEY_DOWN) {
            if (historyIndex != -1) {
                if (historyIndex < (int)commandHistory.size() - 1) {
                    historyIndex++;
                    commandInput = commandHistory[historyIndex];
                } else {
                    historyIndex = -1;
                    commandInput = "";
                }
            }
        }
        else if (key == OF_KEY_RETURN) {
            if (!commandInput.empty()) {
                commandHistory.push_back(commandInput);
                historyIndex = -1; // Reset history navigation
                executeCommand(commandInput);
                commandInput = "";
            }
        }
        else if (key >= 32 && key < 127) {
            commandInput += (char)key;
        }
    }
}

void LiveConsole::executeCommand(const std::string& cmd) {
    terminalHistory.push_back("> " + cmd);
    std::string trimmed = trim(cmd);
    
    if (trimmed == "help") {
        terminalHistory.push_back("Available commands:");
        terminalHistory.push_back("  help                          Show this info");
        terminalHistory.push_back("  clear                         Clear terminal");
        terminalHistory.push_back("  [node] | [node] | ...         Pipe textures (e.g. cam | fx | output)");
        terminalHistory.push_back("  [node].[param] = [value]      Set parameter (e.g. fx.pixelSort = 0.5)");
        terminalHistory.push_back("  disconnect [node]             Disconnect all node inputs");
        terminalHistory.push_back("  generate [node] \"[prompt]\"    Generate an AI Shader");
        terminalHistory.push_back("  list                          List all nodes in graph");
        return;
    }
    
    if (trimmed == "clear") {
        terminalHistory.clear();
        return;
    }
    
    if (trimmed == "list") {
        terminalHistory.push_back("Active nodes:");
        for (const auto& pair : nodeGraph->getNodes()) {
            terminalHistory.push_back("  - " + pair.first + " (" + pair.second->typeName + ")");
        }
        return;
    }
    
    // Generate AI Shader
    // format: generate ai_glsl "A rotating neon magenta cube"
    if (trimmed.find("generate ") == 0) {
        std::string args = trim(trimmed.substr(9));
        size_t spacePos = args.find(' ');
        if (spacePos != std::string::npos) {
            std::string targetNode = args.substr(0, spacePos);
            std::string prompt = trim(args.substr(spacePos + 1));
            // remove quotes if present
            if (prompt.length() >= 2 && prompt.front() == '"' && prompt.back() == '"') {
                prompt = prompt.substr(1, prompt.length() - 2);
            }
            
            auto node = nodeGraph->getNode(targetNode);
            if (node && node->typeName == "AiGlslNode") {
                auto aiNode = std::dynamic_pointer_cast<AiGlslNode>(node);
                if (aiNode) {
                    aiNode->generateShader(prompt);
                    terminalHistory.push_back("[SUCCESS] Sent AI generation request to: " + targetNode);
                } else {
                    terminalHistory.push_back("[ERROR] Node is not an AiGlslNode: " + targetNode);
                }
            } else {
                terminalHistory.push_back("[ERROR] AiGlslNode not found: " + targetNode);
            }
        } else {
            terminalHistory.push_back("[ERROR] Invalid syntax. Usage: generate [node] [\"prompt\"]");
        }
        return;
    }
    
    // Disconnect
    if (trimmed.find("disconnect ") == 0) {
        std::string target = trim(trimmed.substr(11));
        auto node = nodeGraph->getNode(target);
        if (node) {
            for (auto& pin : node->inputs) {
                nodeGraph->disconnect(target, pin.name);
            }
            terminalHistory.push_back("[SUCCESS] Disconnected inputs for node: " + target);
        } else {
            terminalHistory.push_back("[ERROR] Node not found: " + target);
        }
        return;
    }
    
    // Parameter assignment: node.param = val
    size_t eqPos = trimmed.find('=');
    if (eqPos != std::string::npos) {
        std::string lhs = trim(trimmed.substr(0, eqPos));
        std::string rhs = trim(trimmed.substr(eqPos + 1));
        
        size_t dotPos = lhs.find('.');
        if (dotPos != std::string::npos) {
            std::string nodeId = trim(lhs.substr(0, dotPos));
            std::string paramName = trim(lhs.substr(dotPos + 1));
            
            auto node = nodeGraph->getNode(nodeId);
            if (node) {
                Pin* pin = node->getInputPin(paramName);
                if (!pin) {
                    // Previously this reported success regardless, so typos and
                    // parameters that simply don't exist looked like they worked.
                    terminalHistory.push_back("[ERROR] No parameter '" + paramName + "' on node '" + nodeId + "'");
                    std::string avail = "";
                    for (const auto& p : node->inputs) {
                        if (p.type == PinType::TEXTURE) continue;
                        avail += (avail.empty() ? "" : ", ") + p.name;
                    }
                    terminalHistory.push_back(avail.empty()
                        ? "          (this node has no settable parameters)"
                        : "          available: " + avail);
                } else if (pin->type == PinType::TEXTURE) {
                    terminalHistory.push_back("[ERROR] '" + paramName + "' is a texture input - connect it with | instead");
                } else {
                    try {
                        float val = std::stof(rhs);
                        // Keep both fields in step: INT/BOOL-backed pins are read
                        // as intVal, FLOAT pins as floatVal.
                        pin->floatVal = val;
                        pin->intVal = (int)val;
                        terminalHistory.push_back("[SUCCESS] Set " + nodeId + "." + paramName + " = " + rhs);
                    } catch (...) {
                        terminalHistory.push_back("[ERROR] Invalid parameter value: " + rhs);
                    }
                }
            } else {
                terminalHistory.push_back("[ERROR] Node not found: " + nodeId);
            }
        } else {
            terminalHistory.push_back("[ERROR] Invalid assignment target: " + lhs);
        }
        return;
    }
    
    // Piping connection: A | B | C
    if (trimmed.find('|') != std::string::npos) {
        std::vector<std::string> parts = split(trimmed, '|');
        std::vector<std::string> cleanNodes;
        for (auto& p : parts) {
            cleanNodes.push_back(trim(p));
        }
        
        bool allOk = true;
        for (size_t i = 0; i < cleanNodes.size() - 1; i++) {
            std::string srcId = cleanNodes[i];
            std::string dstId = cleanNodes[i + 1];
            
            auto srcNode = nodeGraph->getNode(srcId);
            auto dstNode = nodeGraph->getNode(dstId);
            
            if (!srcNode) {
                terminalHistory.push_back("[ERROR] Source node not found: " + srcId);
                allOk = false;
                break;
            }
            if (!dstNode) {
                terminalHistory.push_back("[ERROR] Destination node not found: " + dstId);
                allOk = false;
                break;
            }
            
            // Find texture output pin of srcNode
            std::string srcPinName = "";
            for (const auto& pin : srcNode->outputs) {
                if (pin.type == PinType::TEXTURE) {
                    srcPinName = pin.name;
                    break;
                }
            }
            
            // Find texture input pin of dstNode
            std::string dstPinName = "";
            for (const auto& pin : dstNode->inputs) {
                if (pin.type == PinType::TEXTURE) {
                    dstPinName = pin.name;
                    break;
                }
            }
            
            if (srcPinName.empty() || dstPinName.empty()) {
                terminalHistory.push_back("[ERROR] No compatible texture pins between " + srcId + " and " + dstId);
                allOk = false;
                break;
            }
            
            if (nodeGraph->connect(srcId, srcPinName, dstId, dstPinName)) {
                terminalHistory.push_back("[SUCCESS] Connected " + srcId + "." + srcPinName + " -> " + dstId + "." + dstPinName);
            } else {
                terminalHistory.push_back("[ERROR] Connection failed between " + srcId + " and " + dstId);
                allOk = false;
                break;
            }
        }
        
        if (allOk) {
            terminalHistory.push_back("[SUCCESS] Pipe layout created successfully.");
        }
        return;
    }
    
    terminalHistory.push_back("[ERROR] Unknown command syntax: " + trimmed);
}

void LiveConsole::compileShaderFromEditor() {
    auto glslNode = std::dynamic_pointer_cast<GlslEditorNode>(nodeGraph->getNode("glsl"));
    if (glslNode) {
        std::string source = "";
        for (const auto& line : shaderLines) {
            source += line + "\n";
        }
        glslNode->shaderSource = source;
        bool success = glslNode->compileShader();
        if (success) {
            terminalHistory.push_back("[SUCCESS] GLSL shader recompiled successfully.");
        } else {
            terminalHistory.push_back("[ERROR] " + glslNode->compileErrorMessage);
        }
    }
}

void LiveConsole::loadShaderToEditor() {
    if (!nodeGraph) return;
    auto glslNode = std::dynamic_pointer_cast<GlslEditorNode>(nodeGraph->getNode("glsl"));
    if (glslNode) {
        shaderLines = split(glslNode->shaderSource, '\n');
        if (shaderLines.empty()) shaderLines.push_back("");
        cursorLine = std::min(cursorLine, (int)shaderLines.size() - 1);
        cursorCol = std::min(cursorCol, (int)shaderLines[cursorLine].length());
    }
}

void LiveConsole::drawSyntaxHighlightedString(const std::string& text, float x, float y) {
    // Standard drawing
    ofSetColor(240, 240, 240);
    ofDrawBitmapString(text, x, y);
}
