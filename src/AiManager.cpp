#include "AiManager.h"

// Gemini model used for shader generation. This is the moving "latest flash"
// alias rather than a pinned version: Google retires specific versions and
// blocks new projects from using older ones (gemini-2.5-flash already returns
// 404 "no longer available to new users"), so pinning quietly rots. Verified
// resolving to gemini-3.6-flash. Pin a concrete version here only if a future
// model starts generating shaders that will not compile.
static const char* kGeminiModel = "gemini-flash-latest";

void AiManager::setup() {
    ofFile file("api_key.txt");
    if (file.exists()) {
        apiKey = file.readToBuffer().getText();
        // trim whitespace
        ofStringReplace(apiKey, "\n", "");
        ofStringReplace(apiKey, "\r", "");
        ofStringReplace(apiKey, " ", "");
        hasKey = !apiKey.empty();
        if (hasKey) {
            // Log the length only - never the key itself.
            ofLogNotice("AiManager") << "API key loaded (" << apiKey.length() << " chars).";
        } else {
            ofLogError("AiManager") << "api_key.txt is empty - paste your Gemini API key into it. AI generation disabled.";
        }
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
        req.url = "https://generativelanguage.googleapis.com/v1beta/models/"
                  + std::string(kGeminiModel) + ":generateContent?key=" + key;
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
    return "Write a GLSL 120 fragment shader for openFrameworks (OpenGL 2.1). "
           "Write the result to gl_FragColor. Do not use #version 150, 'in'/'out' "
           "qualifiers, or any GLSL 3.x syntax.\n"
           "These uniforms are provided; declare only the ones you use:\n"
           "  uniform sampler2DRect tex0;  // input video/texture from the node graph\n"
           "  uniform vec2 resolution;     // canvas size in pixels\n"
           "  uniform float time;          // seconds since start, for animation\n"
           "  uniform int hasInput;        // 1 if tex0 is connected, 0 if not\n"
           "COORDINATES - this is critical:\n"
           "- Use gl_FragCoord.xy for the current pixel position. It ranges from "
           "0 to resolution, NOT 0 to 1. For normalized coordinates divide by "
           "resolution: vec2 uv = gl_FragCoord.xy / resolution;\n"
           "- tex0 is a RECTANGLE texture. Sample it with texture2DRect(tex0, p) "
           "where p is in PIXEL coordinates (0 to resolution), never 0 to 1. "
           "Never call texture2D() on tex0, and never multiply a coordinate that "
           "is already in pixels by resolution.\n"
           "- If the effect does not need the incoming image, ignore tex0 entirely "
           "and generate the visual procedurally from gl_FragCoord and time.\n"
           "Reply with ONLY the raw GLSL wrapped in a ```glsl markdown block - no "
           "explanation, no comments outside the code. The shader MUST compile.\n"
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
