#pragma once

#include "Node.h"
#include "FolderWatcher.h"
#include "MacHelper.h"
#include "ofMain.h"
#include <future>

class FolderScannerNode : public ::Node {
public:
    struct Slide {
        ofImage image;
        std::string path;
        bool isPDF = false;
        int pdfPageCount = 0;
    };
    
    FolderWatcher watcher;
    std::vector<Slide> loadedSlides;
    std::vector<int> playOrder;
    
    int currentIndex = -1;
    int activeSlideIdx = -1;
    int currentPDFPage = 0;
    
    float lastSlideTime = 0;
    bool bNeedsSync = false;
    std::vector<std::string> pendingFiles;
    
    ofTexture currentPDFTexture;
    ofFbo outputFbo;
    ofFbo slitscanFbo;
    
    std::future<ofPixels> futurePDF;
    bool bPDFLoading = false;
    
    static const int HISTORY_SIZE = 10;
    ofFbo slideHistory[HISTORY_SIZE];
    int historyHead = 0;
    int historyCount = 0;
    bool bNeedsHistoryUpdate = false;
    
    FolderScannerNode() {
        id = "folder_scanner";
        typeName = "FolderScannerNode";
        outputs.push_back({"out", PinType::TEXTURE, false});
        
        inputs.push_back({"duration", PinType::FLOAT, true});
        inputs.back().minVal = 0.1f;
        inputs.back().maxVal = 10.0f;
        setFloatValue("duration", 2.0f);
        
        inputs.push_back({"play", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("play", 1);
        
        inputs.push_back({"random", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("random", 0);
        
        inputs.push_back({"next", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("next", 0);
        
        inputs.push_back({"prev", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("prev", 0);
        
        inputs.push_back({"slit_rand", PinType::FLOAT, true});
        inputs.back().maxVal = 20.0f;
        setFloatValue("slit_rand", 0.0f);
        
        inputs.push_back({"slit_spd", PinType::FLOAT, true});
        inputs.back().maxVal = 50.0f;
        setFloatValue("slit_spd", 10.0f);
        
        inputs.push_back({"slit_size", PinType::FLOAT, true});
        inputs.back().maxVal = 600.0f;
        setFloatValue("slit_size", 10.0f);
    }
    
    void setup(int w, int h) override {
        outputFbo.allocate(w, h, GL_RGBA);
        outputFbo.getTexture().setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        
        slitscanFbo.allocate(w, h, GL_RGBA);
        slitscanFbo.begin();
        ofClear(0, 0, 0, 0);
        slitscanFbo.end();
        
        for (int i = 0; i < HISTORY_SIZE; i++) {
            slideHistory[i].allocate(w, h, GL_RGBA);
            slideHistory[i].begin();
            ofClear(0, 0, 0, 0);
            slideHistory[i].end();
        }
        
        ofAddListener(watcher.filesChanged, this, &FolderScannerNode::onFilesChanged);
    }
    
    ~FolderScannerNode() {
        ofRemoveListener(watcher.filesChanged, this, &FolderScannerNode::onFilesChanged);
    }
    
    void loadFolder(const std::string& path) {
        watcher.setup(path);
    }
    
    void onFilesChanged(std::vector<std::string> & files) {
        pendingFiles = files;
        bNeedsSync = true;
    }
    
    void updatePlayOrder() {
        playOrder.clear();
        for (int i = 0; i < loadedSlides.size(); i++) {
            playOrder.push_back(i);
        }
        if (getIntValue("random") > 0) {
            ofShuffle(playOrder);
        }
        if (!playOrder.empty() && currentIndex >= playOrder.size()) {
            currentIndex = 0;
        }
    }
    
    void loadCurrentPDFPage() {
        if (activeSlideIdx >= 0 && activeSlideIdx < loadedSlides.size()) {
            auto& slide = loadedSlides[activeSlideIdx];
            if (slide.isPDF) {
                bPDFLoading = true;
                std::string p = slide.path;
                int page = currentPDFPage;
                int w = outputFbo.getWidth();
                int h = outputFbo.getHeight();
                
                futurePDF = std::async(std::launch::async, [p, page, w, h]() {
                    ofPixels pix;
                    MacHelper::renderPDFPageToPixels(p, page, w, h, pix);
                    return pix;
                });
            } else {
                bNeedsHistoryUpdate = true;
            }
        }
    }
    
    void nextSlide() {
        if (loadedSlides.empty()) return;
        
        if (activeSlideIdx >= 0 && loadedSlides[activeSlideIdx].isPDF) {
            currentPDFPage++;
            if (currentPDFPage < loadedSlides[activeSlideIdx].pdfPageCount) {
                loadCurrentPDFPage();
                lastSlideTime = ofGetElapsedTimef();
                return;
            }
        }
        
        currentIndex++;
        if (currentIndex >= playOrder.size()) currentIndex = 0;
        
        activeSlideIdx = playOrder[currentIndex];
        currentPDFPage = 0;
        loadCurrentPDFPage();
        lastSlideTime = ofGetElapsedTimef();
    }
    
    void prevSlide() {
        if (loadedSlides.empty()) return;
        
        if (activeSlideIdx >= 0 && loadedSlides[activeSlideIdx].isPDF) {
            currentPDFPage--;
            if (currentPDFPage >= 0) {
                loadCurrentPDFPage();
                lastSlideTime = ofGetElapsedTimef();
                return;
            }
        }
        
        currentIndex--;
        if (currentIndex < 0) currentIndex = playOrder.size() - 1;
        
        activeSlideIdx = playOrder[currentIndex];
        if (loadedSlides[activeSlideIdx].isPDF) {
            currentPDFPage = loadedSlides[activeSlideIdx].pdfPageCount - 1;
        } else {
            currentPDFPage = 0;
        }
        loadCurrentPDFPage();
        lastSlideTime = ofGetElapsedTimef();
    }
    
    void update() override {
        watcher.update();
        
        if (bNeedsSync) {
            bNeedsSync = false;
            std::string curPath = (activeSlideIdx >= 0 && activeSlideIdx < loadedSlides.size()) ? loadedSlides[activeSlideIdx].path : "";
            
            loadedSlides.clear();
            for (auto& path : pendingFiles) {
                Slide s;
                s.path = path;
                std::string ext = ofToLower(ofFilePath::getFileExt(path));
                if (ext == "pdf") {
                    s.isPDF = true;
                    s.pdfPageCount = MacHelper::getPDFPageCount(path);
                    if (s.pdfPageCount > 0) loadedSlides.push_back(s);
                } else {
                    s.isPDF = false;
                    if (s.image.load(path)) {
                        loadedSlides.push_back(s);
                    }
                }
            }
            
            updatePlayOrder();
            
            if (loadedSlides.empty()) {
                activeSlideIdx = -1;
                currentIndex = -1;
            } else {
                bool found = false;
                for (int i = 0; i < playOrder.size(); i++) {
                    if (loadedSlides[playOrder[i]].path == curPath) {
                        currentIndex = i;
                        activeSlideIdx = playOrder[currentIndex];
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    currentIndex = 0;
                    activeSlideIdx = playOrder[currentIndex];
                    currentPDFPage = 0;
                    loadCurrentPDFPage();
                }
            }
        }
        
        if (bPDFLoading && futurePDF.valid() && futurePDF.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            ofPixels pix = futurePDF.get();
            if (pix.isAllocated()) {
                currentPDFTexture.allocate(pix);
                bNeedsHistoryUpdate = true;
            }
            bPDFLoading = false;
        }
        
        static int lastNext = 0;
        int curNext = getIntValue("next");
        if (curNext == 1 && lastNext == 0) { nextSlide(); }
        lastNext = curNext;
        
        static int lastPrev = 0;
        int curPrev = getIntValue("prev");
        if (curPrev == 1 && lastPrev == 0) { prevSlide(); }
        lastPrev = curPrev;
        
        if (getIntValue("play") > 0 && loadedSlides.size() > 0 && !bPDFLoading) {
            float dur = getFloatValue("duration");
            if (ofGetElapsedTimef() - lastSlideTime > dur) {
                nextSlide();
            }
        }
        
        float slitRand = getFloatValue("slit_rand");
        float slitSpd = getFloatValue("slit_spd");
        float slitSize = getFloatValue("slit_size");
        
        ofTexture* currentTex = nullptr;
        if (activeSlideIdx >= 0 && activeSlideIdx < loadedSlides.size()) {
            auto& slide = loadedSlides[activeSlideIdx];
            if (slide.isPDF && currentPDFTexture.isAllocated()) {
                currentTex = &currentPDFTexture;
            } else if (!slide.isPDF && slide.image.isAllocated()) {
                currentTex = &const_cast<ofTexture&>(slide.image.getTexture());
            }
        }
        
        if (currentTex && bNeedsHistoryUpdate) {
            float ww = outputFbo.getWidth();
            float wh = outputFbo.getHeight();
            float srcW = currentTex->getWidth();
            float srcH = currentTex->getHeight();
            float scale = std::min(ww / srcW, wh / srcH);
            float destW = srcW * scale;
            float destH = srcH * scale;
            
            slideHistory[historyHead].begin();
            ofClear(0, 0, 0, 255);
            ofSetColor(255);
            currentTex->draw((ww - destW) * 0.5, (wh - destH) * 0.5, destW, destH);
            slideHistory[historyHead].end();
            
            historyHead = (historyHead + 1) % HISTORY_SIZE;
            if (historyCount < HISTORY_SIZE) historyCount++;
            
            bNeedsHistoryUpdate = false;
        }
        
        outputFbo.begin();
        ofClear(0, 0, 0, 255);
        
        if (currentTex) {
            float ww = outputFbo.getWidth();
            float wh = outputFbo.getHeight();
            
            if (slitRand > 0.0f && historyCount > 0) {
                slitscanFbo.begin();
                ofEnableAlphaBlending();
                ofSetColor(0, 0, 0, 5); // Slight fade
                ofDrawRectangle(0, 0, ww, wh);

                ofSetColor(255, 255);
                int numSlices = (int)slitSpd;
                for (int i = 0; i < numSlices; i++) {
                    ofTexture* srcTex = currentTex;
                    
                    if (ofRandom(1.0) < (slitRand * 0.5) && historyCount > 1) {
                        int hIdx = (int)ofRandom(historyCount);
                        srcTex = &slideHistory[hIdx].getTexture();
                    }
                    
                    float srcW = srcTex->getWidth();
                    float srcH = srcTex->getHeight();
                    float scale = std::min(ww / srcW, wh / srcH);
                    float destW = srcW * scale;
                    float destH = srcH * scale;
                    float destX = (ww - destW) * 0.5;
                    float destY = (wh - destH) * 0.5;

                    float sliceY = ofRandom(destY, destY + destH);
                    float sliceH = ofRandom(2, slitSize + (50 * slitRand));
                    float texY = ofMap(sliceY, destY, destY + destH, 0, srcH);
                    float texH = sliceH / scale;
                    
                    float offsetX = ofRandom(-50 * slitRand, 50 * slitRand);
                    
                    srcTex->drawSubsection(destX + offsetX, sliceY, destW, sliceH, 0, texY, srcW, texH);
                }
                slitscanFbo.end();
                
                ofSetColor(255);
                slitscanFbo.draw(0, 0);
            } else {
                ofSetColor(255);
                float srcW = currentTex->getWidth();
                float srcH = currentTex->getHeight();
                float scale = std::min(ww / srcW, wh / srcH);
                float destW = srcW * scale;
                float destH = srcH * scale;
                currentTex->draw((ww - destW) * 0.5, (wh - destH) * 0.5, destW, destH);
                
                // Clear slitscan buffer for when it's activated again
                slitscanFbo.begin();
                ofClear(0, 0, 0, 0);
                slitscanFbo.end();
            }
        }
        
        outputFbo.end();
        
        getOutputPin("out")->textureVal = &outputFbo.getTexture();
    }
};
