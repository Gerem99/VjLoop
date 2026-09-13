#pragma once
#include <string>
#include <vector>
#include "ofMain.h"

namespace MacHelper {
    void runHostedState();
    std::string openFileDialog(const std::string& title, const std::vector<std::string>& allowedExtensions);
    
    // PDF Rendering
    int getPDFPageCount(const std::string& path);
    bool getPDFPageSize(const std::string& path, int pageIndex, float& width, float& height);
    bool renderPDFPageToPixels(const std::string& path, int pageIndex, int targetWidth, int targetHeight, ofPixels& pixels);
}
