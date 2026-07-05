#pragma once

#include "ofMain.h"
#include <mutex>
#include <thread>
#include <queue>

class AiManager {
public:
    static AiManager& getInstance() {
        static AiManager instance;
        return instance;
    }

    void setup();
    void update(); // Called on main thread to dispatch events safely
    
    // Asks Gemini for a shader. Returns a unique request ID.
    int requestGlslShader(const std::string& prompt);

    // Event fired when a shader is successfully generated
    // <RequestID, GLSLCode>
    ofEvent<std::pair<int, std::string>> onShaderGenerated;

private:
    AiManager() {}
    std::string apiKey;
    bool hasKey = false;
    int requestCounter = 0;

    struct ResponseData {
        int id;
        std::string glsl;
    };

    std::queue<ResponseData> responseQueue;
    std::mutex queueMutex;
    
    std::string buildPrompt(const std::string& userPrompt);
    std::string extractGlsl(const std::string& apiResponse);
};
