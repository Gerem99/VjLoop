#pragma once
#include <string>
#include <vector>

namespace MacHelper {
    void runHostedState();
    std::string openFileDialog(const std::string& title, const std::vector<std::string>& allowedExtensions);
}
