#pragma once
#include "ofMain.h"
#include <map>
#include <string>
#include <vector>

class DataPool {
public:
    static DataPool& getInstance() {
        static DataPool instance;
        return instance;
    }

    void publishFloat(const std::string& name, float value) {
        floatData[name] = value;
    }

    bool hasFloat(const std::string& name) const {
        return floatData.find(name) != floatData.end();
    }

    float getFloat(const std::string& name, float defaultVal = 0.0f) const {
        auto it = floatData.find(name);
        if (it != floatData.end()) return it->second;
        return defaultVal;
    }

    std::vector<std::string> getAvailableFloatSources() const {
        std::vector<std::string> sources;
        for (const auto& pair : floatData) {
            sources.push_back(pair.first);
        }
        return sources;
    }

private:
    DataPool() {}
    std::map<std::string, float> floatData;
};
