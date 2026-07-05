#include "TextGeneratorPlugin.h"
#include "InputManager.h"

TextGeneratorPlugin::TextGeneratorPlugin() {
    name = "Text Generator";
    
    params.setName(name);
    params.add(active);
    params.add(opacity);
    params.add(liveTextInput);
    params.add(colorPicker);
    params.add(fontSizeSlider);
    params.add(scaleSlider);
    params.add(speedSlider);
    params.add(posXSlider);
    params.add(posYSlider);
    params.add(bAutoScramble);
    params.add(scrambleSpeed);
    params.add(fontIndexSlider);
    params.add(alignmentSlider);
    params.add(letterSpacingSlider);
    params.add(outlineThicknessSlider);
    params.add(bWaveEffect);
    params.add(waveFreqSlider);
    params.add(waveAmpSlider);
    params.add(bGlowEffect);
    params.add(glowDistanceSlider);
    params.add(bTrailEffect);
    params.add(trailAmount);
    params.add(bAsciiMode);
    params.add(asciiResolution);
}

TextGeneratorPlugin::~TextGeneratorPlugin() {}

void TextGeneratorPlugin::setup(int width, int height) {
    canvasWidth = width;
    canvasHeight = height;

    originalText = liveTextInput;
    currentText = originalText;

    trailFbo.allocate(width, height, GL_RGBA);
    prevFbo.allocate(width, height, GL_RGBA);
    
    trailFbo.begin(); ofClear(0, 0, 0, 0); trailFbo.end();
    prevFbo.begin(); ofClear(0, 0, 0, 0); prevFbo.end();

    // --- Font Discovery ---
    vector<string> fontDirs;
    fontDirs.push_back("/System/Library/Fonts");
    fontDirs.push_back("/Library/Fonts");
    fontDirs.push_back(ofFilePath::getUserHomeDir() + "/Library/Fonts");

    auto isDingbat = [](const string& path) {
        string lowerName = ofToLower(ofFilePath::getFileName(path));
        return (lowerName.find("dingbat") != string::npos ||
                lowerName.find("webdings") != string::npos ||
                lowerName.find("wingdings") != string::npos ||
                lowerName.find("symbol") != string::npos ||
                lowerName.find("ornament") != string::npos ||
                lowerName.find("emoji") != string::npos ||
                lowerName.find("math") != string::npos);
    };

    for (const string& dir : fontDirs) {
        ofDirectory fontDir(dir);
        if (fontDir.exists()) {
            fontDir.allowExt("ttf");
            fontDir.allowExt("otf");
            fontDir.allowExt("ttc");
            fontDir.listDir();
            for (int i = 0; i < fontDir.size(); i++) {
                string path = fontDir.getPath(i);
                if (!isDingbat(path)) {
                    systemFonts.push_back(path);
                }
            }
        }
    }
    
    std::sort(systemFonts.begin(), systemFonts.end(), [&](const string& a, const string& b) {
        return ofToLower(ofFilePath::getFileName(a)) < ofToLower(ofFilePath::getFileName(b));
    });
    
    if (systemFonts.empty()) {
        systemFonts.push_back(OF_TTF_SANS);
    }
    fontIndexSlider.setMax(max(0, (int)systemFonts.size() - 1));

    currentFontIndex = 0;
    loadFont(currentFontIndex);
    
    posXSlider.setMax(width);
    posYSlider.setMax(height);
    posXSlider = width / 2;
    posYSlider = height / 2;
}

void TextGeneratorPlugin::loadFont(int index) {
    if (systemFonts.empty()) return;
    
    int startIdx = index % systemFonts.size();
    bool loaded = false;
    currentFontIndex = startIdx;
    
    do {
        string path = systemFonts[currentFontIndex];
        ofTrueTypeFontSettings settings(path, fontSizeSlider);
        settings.antialiased = true;
        settings.addRange(ofUnicode::Space);
        settings.addRange(ofUnicode::Latin);
        settings.addRange(ofUnicode::Latin1Supplement);
        settings.addRange(ofUnicode::Dingbats);
        settings.addRange(ofUnicode::MiscSymbols);
        
        loaded = font.load(settings);
        if (!loaded) {
            currentFontIndex = (currentFontIndex + 1) % systemFonts.size();
        }
    } while (!loaded && currentFontIndex != startIdx);

    if (!loaded) {
        font.load(OF_TTF_SANS, fontSizeSlider);
    }
}

void TextGeneratorPlugin::update(InputManager& inputManager) {
    if (!active || opacity == 0.0f) return;

    // Sync Text from GUI if it changed
    string guiText = liveTextInput;
    
    // Replace literal "\n" strings from GUI with actual newlines
    size_t pos = 0;
    while((pos = guiText.find("\\n", pos)) != string::npos) {
         guiText.replace(pos, 2, "\n");
         pos += 1;
    }

    if (guiText != originalText && guiText != "Type here...") {
        originalText = guiText;
    }

    // Determine currentText non-destructively
    currentText = originalText;
    if (bAutoScramble) {
        static string scrambledText = "";
        static int lastScrambleFrame = 0;
        int interval = (int)ofMap(scrambleSpeed, 0.1f, 10.0f, 60.0f, 1.0f);
        if (ofGetFrameNum() - lastScrambleFrame >= max(1, interval) || scrambledText.length() != originalText.length()) {
            scrambledText = originalText;
            for (int i = 0; i < scrambledText.length(); i++) {
                if (scrambledText[i] != '\n' && scrambledText[i] != ' ') {
                    scrambledText[i] = (char)ofRandom(33, 126);
                }
            }
            lastScrambleFrame = ofGetFrameNum();
        }
        currentText = scrambledText;
    }

    // Debounced Font Index Loading
    static int lastFontIndex = -1;
    static float lastFontIndexChangeTime = 0;
    static int pendingFontIndex = -1;
    
    if (fontIndexSlider != lastFontIndex) {
        if (fontIndexSlider != pendingFontIndex) {
            pendingFontIndex = fontIndexSlider;
            lastFontIndexChangeTime = ofGetElapsedTimef();
        }
        if (ofGetElapsedTimef() - lastFontIndexChangeTime > 0.25f) {
            currentFontIndex = pendingFontIndex;
            loadFont(currentFontIndex);
            lastFontIndex = fontIndexSlider;
        }
    }

    // Debounced Font Size Loading
    static int lastLoadedFontSize = -1;
    static float lastFontSizeChangeTime = 0;
    static int pendingFontSize = -1;
    
    if (fontSizeSlider != lastLoadedFontSize) {
        if (fontSizeSlider != pendingFontSize) {
            pendingFontSize = fontSizeSlider;
            lastFontSizeChangeTime = ofGetElapsedTimef();
        }
        if (ofGetElapsedTimef() - lastFontSizeChangeTime > 0.25f) {
            loadFont(currentFontIndex);
            lastLoadedFontSize = fontSizeSlider;
        }
    }
}

void TextGeneratorPlugin::draw(ofFbo& renderTarget, InputManager& inputManager) {
    trailFbo.begin();
    ofClear(0, 0, 0, 0);
    
    if (bTrailEffect) {
        ofEnableBlendMode(OF_BLENDMODE_DISABLED);
        ofSetColor(255, 255, 255, trailAmount);
        prevFbo.draw(0, 0);
        ofEnableBlendMode(OF_BLENDMODE_ALPHA);
    }

    ofPushStyle();
    ofSetColor(colorPicker);
    if (font.isLoaded()) {
        float actualWidth = 0;
        vector<string> textLines = ofSplitString(currentText, "\n", false, false);
        for(auto& line : textLines) {
            float lw = 0;
            for(auto c : ofUTF8Iterator(line)) {
                string s; ofUTF8Append(s, c);
                lw += font.stringWidth(s) * letterSpacingSlider;
            }
            if(lw > actualWidth) actualWidth = lw;
        }
        
        float overallStartX = 0;
        if (alignmentSlider == 1) overallStartX = -actualWidth / 2.0f;
        else if (alignmentSlider == 2) overallStartX = -actualWidth;
        
        if (speedSlider > 0.0f) {
            scrollOffset -= speedSlider;
            float wrapThreshold = -(overallStartX + actualWidth) * scaleSlider;
            if (scrollOffset < wrapThreshold) {
                scrollOffset = canvasWidth - overallStartX * scaleSlider;
            }
        } else {
            scrollOffset = 0.0f;
        }

        ofPushMatrix();
        if (speedSlider > 0.0f) ofTranslate(scrollOffset, posYSlider);
        else ofTranslate(posXSlider, posYSlider);
        
        ofScale(scaleSlider);
        drawCustomText(font, currentText, letterSpacingSlider, bWaveEffect, waveFreqSlider, waveAmpSlider, bGlowEffect, glowDistanceSlider, outlineThicknessSlider, alignmentSlider);
        ofPopMatrix();
    }
    ofPopStyle();
    trailFbo.end();

    prevFbo.begin();
    ofClear(0, 0, 0, 0);
    ofSetColor(255);
    ofEnableBlendMode(OF_BLENDMODE_DISABLED);
    trailFbo.draw(0, 0);
    ofEnableBlendMode(OF_BLENDMODE_ALPHA);
    prevFbo.end();

    renderTarget.begin();
    ofClear(0, 0, 0, 0);
    if (!bAsciiMode) {
        ofSetColor(255);
        trailFbo.draw(0, 0);
    } else {
        ofPixels pixels;
        trailFbo.readToPixels(pixels);
        string asciiChars = "  .,:;i1tfLCG08@";
        ofPushStyle();
        ofSetColor(colorPicker);
        int res = asciiResolution;
        for (int y = 0; y < pixels.getHeight(); y += res) {
            for (int x = 0; x < pixels.getWidth(); x += res) {
                ofColor c = pixels.getColor(x, y);
                float brightness = c.getBrightness();
                if (brightness > 10) {
                    int charIndex = ofMap(brightness, 0, 255, 0, asciiChars.length() - 1, true);
                    string character = string(1, asciiChars[charIndex]);
                    ofDrawBitmapString(character, x, y);
                }
            }
        }
        ofPopStyle();
    }
    renderTarget.end();
}

void TextGeneratorPlugin::drawCustomText(ofTrueTypeFont& font, const string& text, float letterSpacing, bool wave, float waveFreq, float waveAmp, bool glow, int glowDistance, int outlineThickness, int alignment) {
    vector<string> lines = ofSplitString(text, "\n", false, false);
    float lineHeight = font.getLineHeight();
    float totalHeight = lines.size() * lineHeight;
    float startY = -totalHeight / 2.0f + font.getAscenderHeight() / 2.0f;

    for (size_t l = 0; l < lines.size(); l++) {
        string line = lines[l];
        float totalWidth = 0;
        vector<string> chars;
        vector<float> charWidths;
        
        for (auto c : ofUTF8Iterator(line)) {
            string s = "";
            ofUTF8Append(s, c);
            chars.push_back(s);
            charWidths.push_back(font.stringWidth(s));
        }
        
        for (size_t i = 0; i < chars.size(); i++) totalWidth += charWidths[i] * letterSpacing;
        
        float startX = 0;
        if (alignment == 1) startX = -totalWidth / 2.0f;
        else if (alignment == 2) startX = -totalWidth;
        
        float currentX = startX;
        float currentY = startY + l * lineHeight;
        
        for (size_t i = 0; i < chars.size(); i++) {
            float yOffset = 0;
            if (wave) yOffset = sin(ofGetElapsedTimef() * waveFreq + i * 0.5f) * waveAmp;
            
            if (glow) {
                ofPushStyle();
                ofSetColor(0, 0, 0, 80);
                for (int g = 1; g <= glowDistance; g+=3) {
                    font.drawString(chars[i], currentX + g, currentY + yOffset + g);
                    font.drawString(chars[i], currentX - g, currentY + yOffset - g);
                }
                ofPopStyle();
            }
            
            if (outlineThickness > 0) {
                ofPushStyle();
                ofSetColor(0, 0, 0, 255);
                static const int dx[] = {-1,  0,  1, -1, 1, -1, 0, 1};
                static const int dy[] = {-1, -1, -1,  0, 0,  1, 1, 1};
                for (int d = 0; d < 8; d++) {
                    font.drawString(chars[i], currentX + dx[d] * outlineThickness, currentY + yOffset + dy[d] * outlineThickness);
                }
                ofPopStyle();
            }
            
            font.drawString(chars[i], currentX, currentY + yOffset);
            currentX += charWidths[i] * letterSpacing;
        }
    }
}

ofParameterGroup& TextGeneratorPlugin::getParameters() {
    return params;
}

void TextGeneratorPlugin::drawPreview(float x, float y, float w, float h, InputManager& inputManager) {
    ofPushStyle();
    ofFill();
    ofSetColor(0);
    ofDrawRectangle(x, y, w, h);
    ofSetColor(colorPicker);
    if (font.isLoaded()) {
        ofPushMatrix();
        ofTranslate(x + w/2, y + h/2 + 10);
        float scaleX = w / std::max(10.0f, font.stringWidth("ABC"));
        float scaleY = h / std::max(10.0f, font.getLineHeight());
        float scale = std::min(scaleX, scaleY) * 0.8f;
        ofScale(scale, scale);
        float sw = font.stringWidth("ABC");
        font.drawString("ABC", -sw/2, 0);
        ofPopMatrix();
    } else {
        ofDrawBitmapString("TEXT", x + w/2 - 20, y + h/2);
    }
    ofPopStyle();
}

void TextGeneratorPlugin::keyPressed(int key) {
    if (key == OF_KEY_BACKSPACE) {
        if (!originalText.empty()) {
            string lastChar;
            for (auto c : ofUTF8Iterator(originalText)) {
                lastChar.clear();
                ofUTF8Append(lastChar, c);
            }
            if (!lastChar.empty()) originalText.erase(originalText.size() - lastChar.size());
        }
    } else if (key == OF_KEY_RETURN) {
        originalText += "\n";
    } else if (key == OF_KEY_ESC) {
        originalText = "";
    } else if (key >= 32 && key < 0xFFFE) {
        ofUTF8Append(originalText, key);
    }

    string displayString = originalText;
    size_t pos2 = 0;
    while((pos2 = displayString.find("\n", pos2)) != string::npos) {
         displayString.replace(pos2, 1, "\\n");
         pos2 += 2;
    }
    if (std::string(liveTextInput) != displayString) {
        liveTextInput = displayString;
    }
}
