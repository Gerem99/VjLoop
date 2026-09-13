#include "LiveDatamoshPlugin.h"
#include "InputManager.h"

using namespace ofxCv;
using namespace cv;

struct PixelBR {
    uint8_t r, g, b;
    float getBrightness() const { return 0.299f * r + 0.587f * g + 0.114f * b; }
};

LiveDatamoshPlugin::LiveDatamoshPlugin() {
    name = "Live Datamosh";
    
    params.setName(name);
    params.add(active);
    params.add(opacity);
    params.add(doMosh);
    params.add(moshStrength);
    params.add(feedback);
    params.add(mixAB);
    params.add(doInvert);
    params.add(doThreshold);
    params.add(doPixelate);
    params.add(doPosterize);
    params.add(doEdges);
    params.add(doPixelSort);
    params.add(effectParam);
    params.add(pixelateSize);
    params.add(posterizeLevels);
    params.add(sortThreshold);
    params.add(sortDir);
    params.add(processingScale);
    params.add(sourceSelectA);
    params.add(sourceSelectB);
    params.add(filePathA);
    params.add(filePathATrigger);
    params.add(filePathB);
    params.add(filePathBTrigger);
    params.add(blendMode);
}

LiveDatamoshPlugin::~LiveDatamoshPlugin() {
}

void LiveDatamoshPlugin::setup(int width, int height) {
    canvasWidth = width;
    canvasHeight = height;
    
    vidPlayerA = std::make_shared<ofVideoPlayer>();
    vidPlayerB = std::make_shared<ofVideoPlayer>();
    
    filePathA.addListener(this, &LiveDatamoshPlugin::onFilePathAChanged);
    filePathB.addListener(this, &LiveDatamoshPlugin::onFilePathBChanged);
    filePathATrigger.addListener(this, &LiveDatamoshPlugin::onFilePathATriggered);
    filePathBTrigger.addListener(this, &LiveDatamoshPlugin::onFilePathBTriggered);
}

void LiveDatamoshPlugin::update(InputManager& inputManager) {
    if (!active || opacity == 0.0f) return;

    if (sourceSelectA == 1 && vidPlayerA->isLoaded()) {
        if (!vidPlayerA->isPlaying()) vidPlayerA->play();
        vidPlayerA->update();
    }
    if (sourceSelectB == 1 && vidPlayerB->isLoaded()) {
        if (!vidPlayerB->isPlaying()) vidPlayerB->play();
        vidPlayerB->update();
    }

    ofTexture textureA, textureB;

    auto getTex = [&](int type, std::shared_ptr<ofVideoPlayer> localPlayer) -> ofTexture& {
        if (type == 0) return inputManager.getCameraTexture();
        if (type == 1) {
            // Prefer this plugin's own locally-loaded file over the Global
            // Inputs panel's video, matching GlitchLibraryPlugin's precedence
            // (an override texture from Node Graph wiring still wins first).
            if (inputManager.overrideTex != nullptr) return inputManager.getVideoTexture();
            if (localPlayer->isLoaded()) return localPlayer->getTexture();
            if (inputManager.isVideoActive()) return inputManager.getVideoTexture();
            static ofTexture dummy; return dummy;
        }
        if (type == 2) return inputManager.getSyphonTexture();
        if (type == 3) { // Chain - the running master composite, fed via overrideTex (see ofApp.cpp)
            if (inputManager.overrideTex != nullptr) return inputManager.getCameraTexture();
        }
        static ofTexture dummy; return dummy;
    };

    ofTexture& texA = overrideTexA ? *overrideTexA : getTex(sourceSelectA, vidPlayerA);
    ofTexture& texB = overrideTexB ? *overrideTexB : getTex(sourceSelectB, vidPlayerB);

    processDatamosh(texA, texB);
}

void LiveDatamoshPlugin::onFilePathAChanged(string& path) {
    if (path != "") {
        vidPlayerA->loadAsync(path);
        vidPlayerA->setVolume(0);
        vidPlayerA->setLoopState(OF_LOOP_NORMAL);
        sourceSelectA = 1; // Switch to File input so the loaded video is actually shown
    }
}

void LiveDatamoshPlugin::onFilePathATriggered() {
    string path = MacHelper::openFileDialog("Select Video A for Datamosh", {"mov", "mp4", "m4v", "avi"});
    if (path != "") filePathA = path;
}

void LiveDatamoshPlugin::onFilePathBChanged(string& path) {
    if (path != "") {
        vidPlayerB->loadAsync(path);
        vidPlayerB->setVolume(0);
        vidPlayerB->setLoopState(OF_LOOP_NORMAL);
        sourceSelectB = 1; // Switch to File input so the loaded video is actually shown
    }
}

void LiveDatamoshPlugin::onFilePathBTriggered() {
    string path = MacHelper::openFileDialog("Select Video B for Datamosh", {"mov", "mp4", "m4v", "avi"});
    if (path != "") filePathB = path;
}

bool LiveDatamoshPlugin::loadVideo(string path) {
    filePathA = path;
    sourceSelectA = 1;
    return true;
}

void LiveDatamoshPlugin::processDatamosh(ofTexture& sourceA, ofTexture& sourceB) {
    ofPixels pixA, pixB;
    bool hasA = sourceA.isAllocated();
    bool hasB = sourceB.isAllocated();

    int scale = max(1, processingScale.get());
    int procW = canvasWidth / scale;
    int procH = canvasHeight / scale;

    // ofxCv::FlowFarneback reuses its internal flow matrix as a seed
    // (OPTFLOW_USE_INITIAL_FLOW) once it has flow data. If the processing
    // resolution changes (Processing Scale slider moved live) that seed no
    // longer matches the new frame size and calcOpticalFlowFarneback throws,
    // taking down the whole app - so drop all size-dependent state first.
    if (procW != lastProcW || procH != lastProcH) {
        flow.resetFlow();
        prevFrame = cv::Mat();
        accumulatedMat = cv::Mat();
        lastProcW = procW;
        lastProcH = procH;
    }

    if (hasA) sourceA.readToPixels(pixA);
    if (hasB) sourceB.readToPixels(pixB);

    if (hasA || hasB) {
        cv::Mat matA, matB, currentFrame;
        if (hasA) {
            matA = ofxCv::toCv(pixA);
            if (!matA.empty() && matA.cols > 0 && matA.rows > 0) {
                cv::resize(matA, matA, cv::Size(procW, procH));
                if (matA.channels() == 4) cv::cvtColor(matA, matA, cv::COLOR_RGBA2RGB);
                if (matA.channels() == 1) cv::cvtColor(matA, matA, cv::COLOR_GRAY2RGB);
            }
        }
        if (hasB) {
            matB = ofxCv::toCv(pixB);
            if (!matB.empty() && matB.cols > 0 && matB.rows > 0) {
                cv::resize(matB, matB, cv::Size(procW, procH));
                if (matB.channels() == 4) cv::cvtColor(matB, matB, cv::COLOR_RGBA2RGB);
                if (matB.channels() == 1) cv::cvtColor(matB, matB, cv::COLOR_GRAY2RGB);
            }
        }

        if (!matA.empty() && !matB.empty()) {
            if (matA.size() == matB.size() && matA.type() == matB.type()) {
                cv::addWeighted(matA, 1.0 - (float)mixAB, matB, (float)mixAB, 0, currentFrame);
            } else {
                matA.copyTo(currentFrame); // Fallback if still mismatched
            }
        } else if (!matA.empty()) matA.copyTo(currentFrame);
        else if (!matB.empty()) matB.copyTo(currentFrame);

        if (currentFrame.empty()) return;

        // Effects
        if (doInvert) cv::bitwise_not(currentFrame, currentFrame);
        if (doThreshold) {
            cv::Mat grey; cv::cvtColor(currentFrame, grey, cv::COLOR_RGB2GRAY);
            cv::threshold(grey, grey, effectParam * 255, 255, cv::THRESH_BINARY);
            cv::cvtColor(grey, currentFrame, cv::COLOR_GRAY2RGB);
        }
        if (doPixelate) {
            int pSize = max(1, (int)pixelateSize);
            cv::Mat small; cv::resize(currentFrame, small, cv::Size(max(1,currentFrame.cols/pSize), max(1,currentFrame.rows/pSize)), 0, 0, cv::INTER_LINEAR);
            cv::resize(small, currentFrame, currentFrame.size(), 0, 0, cv::INTER_NEAREST);
        }
        if (doPosterize) {
            int levels = max(2, (int)posterizeLevels);
            currentFrame.convertTo(currentFrame, CV_32F, 1.0/255.0);
            currentFrame = currentFrame * levels;
            for(int i=0; i<currentFrame.rows*currentFrame.cols*currentFrame.channels(); i++) { ((float*)currentFrame.data)[i] = floor(((float*)currentFrame.data)[i]); }
            currentFrame = currentFrame / levels;
            currentFrame.convertTo(currentFrame, CV_8U, 255.0);
        }
        if (doEdges) {
            cv::Mat grey, edges; cv::cvtColor(currentFrame, grey, cv::COLOR_RGB2GRAY);
            cv::Canny(grey, edges, effectParam * 100, effectParam * 200);
            cv::cvtColor(edges, currentFrame, cv::COLOR_GRAY2RGB);
        }
        if (doPixelSort) pixelSort(currentFrame);

        if (doMosh) {
            bool moshed = false;
            try {
                if (!prevFrame.empty() && prevFrame.size() == currentFrame.size()) {
                    cv::Mat greyPrev, greyCurr;
                    cv::cvtColor(prevFrame, greyPrev, cv::COLOR_RGB2GRAY);
                    cv::cvtColor(currentFrame, greyCurr, cv::COLOR_RGB2GRAY);
                    flow.calcOpticalFlow(greyPrev, greyCurr);
                    cv::Mat flowMat = flow.getFlow();

                    if (!flowMat.empty() && flowMat.size() == currentFrame.size()) {
                        cv::Mat mapX(currentFrame.size(), CV_32F), mapY(currentFrame.size(), CV_32F);
                        float force = moshStrength;
                        for (int y = 0; y < mapX.rows; y++) {
                            for (int x = 0; x < mapX.cols; x++) {
                                cv::Vec2f f = flowMat.at<cv::Vec2f>(y, x);
                                mapX.at<float>(y, x) = (float)x - f[0] * force;
                                mapY.at<float>(y, x) = (float)y - f[1] * force;
                            }
                        }
                        cv::Mat warped;
                        if (accumulatedMat.size() == mapX.size() && accumulatedMat.type() == currentFrame.type()) {
                            cv::remap(accumulatedMat, warped, mapX, mapY, cv::INTER_LINEAR);
                            float fb = feedback;
                            cv::addWeighted(warped, fb, currentFrame, 1.0 - fb, 0, accumulatedMat);
                            moshed = true;
                        }
                    }
                }
            } catch (const cv::Exception& e) {
                // Never let an optical-flow edge case (e.g. a resolution change
                // slipping through) take down the whole show - drop this frame
                // and let the size-change reset above resynchronize on the next one.
                ofLogError("LiveDatamoshPlugin") << "Optical flow failed, resetting: " << e.what();
                flow.resetFlow();
                moshed = false;
            }
            if (!moshed) currentFrame.copyTo(accumulatedMat);
        } else currentFrame.copyTo(accumulatedMat);

        currentFrame.copyTo(prevFrame);
        if (!moshedTexture.isAllocated() || moshedTexture.getWidth() != accumulatedMat.cols || moshedTexture.getHeight() != accumulatedMat.rows) {
            moshedTexture.allocate(accumulatedMat.cols, accumulatedMat.rows, GL_RGB);
        }
        moshedTexture.loadData(accumulatedMat.ptr(), accumulatedMat.cols, accumulatedMat.rows, GL_RGB);
    }
}

void LiveDatamoshPlugin::pixelSort(cv::Mat& mat) {
    if (mat.empty() || mat.type() != CV_8UC3) return;
    float threshold = sortThreshold * 255.0f;
    bool horizontal = (sortDir == 0);
    
    if (!horizontal) {
        cv::transpose(mat, mat);
    }

    for (int y = 0; y < mat.rows; y++) {
        PixelBR* row = mat.ptr<PixelBR>(y);
        int x = 0;
        while (x < mat.cols) {
            // Find start of span
            while (x < mat.cols && row[x].getBrightness() < threshold) x++;
            int start = x;
            // Find end of span
            while (x < mat.cols && row[x].getBrightness() >= threshold) x++;
            int end = x;
            
            if (start < end) {
                std::sort(row + start, row + end, [](const PixelBR& a, const PixelBR& b) {
                    return a.getBrightness() < b.getBrightness();
                });
            }
        }
    }

    if (!horizontal) {
        cv::transpose(mat, mat);
    }
}

void LiveDatamoshPlugin::draw(ofFbo& renderTarget, InputManager& inputManager) {
    if (!active || !moshedTexture.isAllocated()) return;

    renderTarget.begin();
    ofClear(0, 0, 0, 0);
    ofPushStyle();
    ofSetColor(255, opacity * 255);
    ofEnableBlendMode(OF_BLENDMODE_ALPHA);
    moshedTexture.draw(0, 0, renderTarget.getWidth(), renderTarget.getHeight());
    ofPopStyle();
    renderTarget.end();
}

void LiveDatamoshPlugin::drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
    ofPushStyle();
    ofFill();
    ofSetColor(0);
    ofDrawRectangle(x, y, w, h);
    if (moshedTexture.isAllocated()) {
        ofSetColor(255);
        moshedTexture.draw(x, y, w, h);
    } else {
        ofSetColor(150);
        ofDrawBitmapString("No Input", x + w/2 - 30, y + h/2);
    }
    ofSetColor(255);
    ofNoFill();
    ofDrawRectangle(x, y, w, h);
    ofDrawBitmapString(name, x + 5, y + 15);
    ofPopStyle();
}

ofParameterGroup& LiveDatamoshPlugin::getParameters() {
    return params;
}
