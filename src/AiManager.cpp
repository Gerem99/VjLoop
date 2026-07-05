#include "AiManager.h"

void AiManager::setup() {
    ofFile file("api_key.txt");
    if (file.exists()) {
        apiKey = file.readToBuffer().getText();
        // trim whitespace
        ofStringReplace(apiKey, "\n", "");
        ofStringReplace(apiKey, "\r", "");
        ofStringReplace(apiKey, " ", "");
        hasKey = !apiKey.empty();
        ofLogNotice("AiManager") << "API Key loaded successfully.";
    } else {
        ofLogError("AiManager") << "api_key.txt not found in bin/data/ directory! AI generation will be disabled.";
    }
}

void AiManager::update() {
    queueMutex.lock();
    while (!responseQueue.empty()) {
        auto res = responseQueue.front();
        responseQueue.pop();
        queueMutex.unlock();
        
        std::pair<int, std::string> eventData = {res.id, res.glsl};
        ofNotifyEvent(onShaderGenerated, eventData, this);
        
        queueMutex.lock();
    }
    queueMutex.unlock();
}

int AiManager::requestGlslShader(const std::string& prompt) {
    if (!hasKey) {
        ofLogError("AiManager") << "Cannot request shader, API key is missing.";
        return -1;
    }
    
    int reqId = requestCounter++;
    std::string sysPrompt = buildPrompt(prompt);
    std::string key = apiKey;
    
    // Launch background thread for HTTP request to prevent freezing the main VJ loop
    std::thread([this, reqId, sysPrompt, key]() {
        ofURLFileLoader loader;
        ofHttpRequest req;
        req.url = "https://generativelanguage.googleapis.com/v1beta/models/gemini-1.5-flash:generateContent?key=" + key;
        req.method = ofHttpRequest::POST;
        req.contentType = "application/json";
        
        ofJson body;
        body["contents"] = ofJson::array({
            ofJson({
                {"parts", ofJson::array({
                    ofJson({{"text", sysPrompt}})
                })}
            })
        });
        
        req.body = body.dump();
        
        ofLogNotice("AiManager") << "Requesting shader ID " << reqId << "...";
        ofHttpResponse res = loader.handleRequest(req);
        
        std::string glsl = "";
        if (res.status == 200) {
            glsl = extractGlsl(res.data.getText());
            ofLogNotice("AiManager") << "Shader ID " << reqId << " received successfully.";
        } else {
            ofLogError("AiManager") << "API Request Failed: " << res.status << " " << res.error;
            ofLogError("AiManager") << res.data.getText();
        }
        
        queueMutex.lock();
        responseQueue.push({reqId, glsl});
        queueMutex.unlock();
        
    }).detach();
    
    return reqId;
}

std::string AiManager::buildPrompt(const std::string& userPrompt) {
    return "Write a GLSL fragment shader compatible with openFrameworks (OpenGL 2.1 / GLSL 120 or 150). "
           "The shader should take a 'uniform sampler2DRect tex0;' as the primary input texture, "
           "'uniform vec2 resolution;' for the canvas size, and 'uniform float time;' for animations. "
           "You must ONLY reply with the raw GLSL code wrapped in a ```glsl markdown block. Do not include any other text or explanations. "
           "The shader MUST compile successfully. "
           "The user's visual request is: " + userPrompt;
}

std::string AiManager::extractGlsl(const std::string& apiResponse) {
    try {
        ofJson json = ofJson::parse(apiResponse);
        std::string text = json["candidates"][0]["content"]["parts"][0]["text"].get<std::string>();
        
        // Extract from markdown ```glsl ... ```
        size_t start = text.find("```glsl");
        if (start != std::string::npos) {
            start += 7;
            size_t end = text.find("```", start);
            if (end != std::string::npos) {
                return text.substr(start, end - start);
            }
        }
        
        // Fallback: extract any markdown code block
        start = text.find("```");
        if (start != std::string::npos) {
            start += 3;
            // Handle optional newline after ```
            if (start < text.length() && text[start] == '\n') start += 1;
            else {
                size_t newline = text.find("\n", start);
                if (newline != std::string::npos) start = newline + 1;
            }
            size_t end = text.find("```", start);
            if (end != std::string::npos) {
                return text.substr(start, end - start);
            }
        }
        
        return text;
    } catch (std::exception& e) {
        ofLogError("AiManager") << "JSON Parsing error: " << e.what();
        return "";
    }
}
