#pragma once

#include "Node.h"
#include "ofxCv.h"

class MotionAnalyzerNode : public ::Node {
public:
    ofFbo lowResFbo;
    ofFbo debugFbo;
    ofPixels currentGray, prevGray;
    ofPixels motionMaskPixels;
    ofTexture motionMaskTex;
    ofxCv::ContourFinder contourFinder;
    
    cv::Mat bgModel;
    
    float smoothedAmount = 0.0f;
    
    MotionAnalyzerNode() {
        id = "motion_analyzer";
        typeName = "MotionAnalyzerNode";
        
        inputs.push_back({"in", PinType::TEXTURE, true});
        inputs.push_back({"sensitivity", PinType::FLOAT, true});
        setFloatValue("sensitivity", 0.1f); 
        
        inputs.push_back({"smoothing", PinType::FLOAT, true});
        setFloatValue("smoothing", 0.05f); 
        
        inputs.push_back({"mask_blur", PinType::INT, true});
        inputs.back().minVal = 0;
        inputs.back().maxVal = 20;
        setIntValue("mask_blur", 5);
        
        inputs.push_back({"mask_dilate", PinType::INT, true});
        inputs.back().minVal = 0;
        inputs.back().maxVal = 10;
        setIntValue("mask_dilate", 2);
        
        inputs.push_back({"mask_invert", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("mask_invert", 0);
        
        inputs.push_back({"trig_lvl_low", PinType::FLOAT, true});
        setFloatValue("trig_lvl_low", 0.2f);
        inputs.push_back({"trig_lvl_med", PinType::FLOAT, true});
        setFloatValue("trig_lvl_med", 0.4f);
        inputs.push_back({"trig_lvl_high", PinType::FLOAT, true});
        setFloatValue("trig_lvl_high", 0.65f);
        
        inputs.push_back({"show_debug", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("show_debug", 1);
        
        inputs.push_back({"show_data", PinType::INT, true});
        inputs.back().isToggle = true;
        setIntValue("show_data", 0);
        
        outputs.push_back({"mask_out", PinType::TEXTURE, false});
        outputs.push_back({"amount_out", PinType::FLOAT, false});
        outputs.push_back({"trig_low", PinType::INT, false});
        outputs.push_back({"trig_med", PinType::INT, false});
        outputs.push_back({"trig_high", PinType::INT, false});
    }
    
    void setup(int w, int h) override {
        lowResFbo.allocate(160, 120, GL_RGB);
        debugFbo.allocate(1920, 1080, GL_RGBA);
        motionMaskTex.allocate(160, 120, GL_LUMINANCE);
        motionMaskTex.setTextureMinMagFilter(GL_NEAREST, GL_NEAREST);
        motionMaskPixels.allocate(160, 120, OF_PIXELS_GRAY);
        currentGray.allocate(160, 120, OF_PIXELS_GRAY);
        
        contourFinder.setMinAreaRadius(1); // Lowered so it catches smaller movements
        contourFinder.setMaxAreaRadius(200);
        contourFinder.setThreshold(127); // Explicitly set threshold for pure black/white mask
        
        // Enable persistent object tracking
        contourFinder.getTracker().setPersistence(15);
        contourFinder.getTracker().setMaximumDistance(64);
    }
    
    void update() override {
        ofTexture* inTex = getConnectedTexture("in");
        if (!inTex || !inTex->isAllocated()) {
            getOutputPin("mask_out")->textureVal = nullptr;
            return;
        }
        
        lowResFbo.begin();
        ofClear(0, 0, 0, 255);
        ofSetColor(255);
        inTex->draw(0, 0, 160, 120);
        lowResFbo.end();
        
        ofPixels lowResPixels;
        lowResFbo.readToPixels(lowResPixels);
        
        int channels = lowResPixels.getNumChannels();
        unsigned char* src = lowResPixels.getData();
        unsigned char* dst = currentGray.getData();
        for(int i = 0; i < 160 * 120; i++) {
            int idx = i * channels;
            dst[i] = (src[idx] + src[idx + 1] + src[idx + 2]) / 3;
        }
        
        int motionPixelCount = 0;
        float sens = getFloatValue("sensitivity");
        if (sens <= 0.01f) sens = 0.01f;
        int diffThreshold = (int)((1.0f - sens) * 100.0f);
        if (diffThreshold < 5) diffThreshold = 5;
        
        cv::Mat srcMat = ofxCv::toCv(currentGray);
        
        if (bgModel.empty()) {
            srcMat.convertTo(bgModel, CV_32F);
        } else {
            // Apply ofxCv operations for better mask generation
            cv::Mat maskMat = ofxCv::toCv(motionMaskPixels);
            
            // 1. Update Background Model (filters out rolling shutter/AC flicker)
            // Use a fixed learning rate for now, or map it. 0.05 is standard.
            cv::accumulateWeighted(srcMat, bgModel, 0.05);
            
            // 2. Absolute Difference against Background Model
            cv::Mat bg8U;
            bgModel.convertTo(bg8U, CV_8U);
            cv::absdiff(srcMat, bg8U, maskMat);
            
            // 3. Blur (reduces noise)
            int blurAmt = getIntValue("mask_blur");
            if (blurAmt > 0) {
                int ksize = (blurAmt % 2 == 0) ? blurAmt + 1 : blurAmt;
                cv::GaussianBlur(maskMat, maskMat, cv::Size(ksize, ksize), 0);
            }
            
            // 4. Threshold (binarize)
            cv::threshold(maskMat, maskMat, diffThreshold, 255, cv::THRESH_BINARY);
            
            // 5. Dilate (expand the mask to cover full regions)
            int dilateAmt = getIntValue("mask_dilate");
            if (dilateAmt > 0) {
                cv::Mat element = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(dilateAmt * 2 + 1, dilateAmt * 2 + 1));
                cv::dilate(maskMat, maskMat, element);
            }
            
            // Calculate motion amount from the binary mask
            motionPixelCount = cv::countNonZero(maskMat);
        }
        
        float motionThreshold = 0.01f; // base area ratio for 1.0 mapping
        float normalizedMotion = ofMap(motionPixelCount, 0, 160 * 120 * motionThreshold, 0.0, 1.0, true);
        float smoothParam = getFloatValue("smoothing");
        if (smoothParam <= 0.001f) smoothParam = 0.001f;
        smoothedAmount = ofLerp(smoothedAmount, normalizedMotion, smoothParam);
        
        contourFinder.findContours(motionMaskPixels);
        
        if (getIntValue("mask_invert") > 0) {
            cv::Mat maskMat = ofxCv::toCv(motionMaskPixels);
            cv::bitwise_not(maskMat, maskMat);
        }
        motionMaskTex.loadData(motionMaskPixels);
        
        if (debugFbo.getWidth() != inTex->getWidth() || debugFbo.getHeight() != inTex->getHeight()) {
            debugFbo.allocate(inTex->getWidth(), inTex->getHeight(), GL_RGBA);
        }
        
        debugFbo.begin();
        ofClear(0, 0, 0, 255);
        
        // Draw the raw Black & White motion mask as the base layer
        ofSetColor(255);
        motionMaskTex.draw(0, 0, debugFbo.getWidth(), debugFbo.getHeight());
        
        if (getIntValue("show_debug") > 0) {
            ofSetColor(255, 0, 128);
            ofNoFill();
            ofSetLineWidth(2.0f);
            
            // Permanent indicator to prove the HUD is rendering
            string hudTitle = "/// MOTION TRACKER HUD ACTIVE ///";
            if (getIntValue("mask_invert") > 0) {
                hudTitle += " [INVERTED]";
            }
            ofDrawBitmapStringHighlight(hudTitle, 20, 30, ofColor(0, 150), ofColor(255, 0, 128));
            
            float scaleX = debugFbo.getWidth() / 160.0f;
            float scaleY = debugFbo.getHeight() / 120.0f;
            
            for(int i = 0; i < contourFinder.size(); i++) {
                ofRectangle rect = ofxCv::toOf(contourFinder.getBoundingRect(i));
                float rx = rect.x * scaleX;
                float ry = rect.y * scaleY;
                float rw = rect.width * scaleX;
                float rh = rect.height * scaleY;
                
                ofSetColor(255, 0, 128);
                ofDrawRectangle(rx, ry, rw, rh);
                
                if (getIntValue("show_data") > 0) {
                    int label = contourFinder.getLabel(i);
                    int age = contourFinder.getTracker().getAge(label);
                    float area = contourFinder.getContourArea(i);
                    
                    ofVec2f cvCentroid = ofxCv::toOf(contourFinder.getCentroid(i));
                    ofVec2f cvVelocity = ofxCv::toOf(contourFinder.getVelocity(i));
                    
                    float cx = cvCentroid.x * scaleX;
                    float cy = cvCentroid.y * scaleY;
                    
                    // Exaggerate velocity for visual vector line
                    float vx = cvVelocity.x * scaleX * 3.0f; 
                    float vy = cvVelocity.y * scaleY * 3.0f;
                    
                    // Draw Crosshair at Centroid
                    ofSetColor(255, 255, 0); // Yellow crosshair
                    ofDrawLine(cx - 10, cy, cx + 10, cy);
                    ofDrawLine(cx, cy - 10, cx, cy + 10);
                    
                    // Draw Velocity Vector
                    ofSetColor(0, 255, 255); // Cyan vector
                    ofDrawLine(cx, cy, cx + vx, cy + vy);
                    
                    // Draw HUD Text Block
                    string info = "TRK_ID : " + ofToString(label) + "\n";
                    info += "AGE    : " + ofToString(age) + "\n";
                    info += "AREA   : " + ofToString((int)area) + "\n";
                    info += "VEL    : " + ofToString((int)sqrt(vx*vx + vy*vy));
                    
                    ofDrawBitmapStringHighlight(info, rx + rw + 10, ry + 15, ofColor(0, 200), ofColor(255));
                } else {
                    ofDrawBitmapStringHighlight("M:" + ofToString(i), rx, ry - 5);
                }
            }
        }
        debugFbo.end();
        
        getOutputPin("mask_out")->textureVal = &debugFbo.getTexture();
        
        Pin* pAmt = getOutputPin("amount_out");
        pAmt->floatVal = smoothedAmount;
        
        getOutputPin("trig_low")->intVal = (smoothedAmount > getFloatValue("trig_lvl_low")) ? 1 : 0;
        getOutputPin("trig_med")->intVal = (smoothedAmount > getFloatValue("trig_lvl_med")) ? 1 : 0;
        getOutputPin("trig_high")->intVal = (smoothedAmount > getFloatValue("trig_lvl_high")) ? 1 : 0;
    }
};
