#pragma once

#include "ofMain.h"
#include <filesystem>
#include <set>

namespace fs = std::filesystem;

class FolderWatcher : public ofThread {
public:
    void setup(string path) {
        if (path != "") {
            setPath(path);
        }
    }

    ~FolderWatcher() {
        stopThread();
        waitForThread(true);
    }

    void setPath(string path) {
        lock();
        folderPath = path;
        knownFiles.clear();
        currentFiles.clear();
        bNeedsNotify = false;
        unlock();
        
        if (!isThreadRunning() && path != "") {
            startThread();
        }
    }

    string getPath() {
        string p;
        lock();
        p = folderPath;
        unlock();
        return p;
    }

    void update() {
        if (bNeedsNotify) {
            lock();
            vector<string> filesCopy = currentFiles;
            bNeedsNotify = false;
            unlock();
            
            ofNotifyEvent(filesChanged, filesCopy, this);
        }
    }

    ofEvent<vector<string>> filesChanged;

protected:
    void threadedFunction() override {
        while (isThreadRunning()) {
            lock();
            string path = folderPath;
            unlock();

            if (path != "" && fs::exists(path)) {
                std::set<string> latestFiles;
                vector<string> latestList;
                
                try {
                    if (fs::is_regular_file(path)) {
                        string ext = ofToLower(fs::path(path).extension().string());
                        if (ext == ".pdf" || ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".gif") {
                            latestFiles.insert(path);
                            latestList.push_back(path);
                        }
                    } else if (fs::is_directory(path)) {
                        for (const auto& entry : fs::directory_iterator(path)) {
                            if (entry.is_regular_file()) {
                                string ext = ofToLower(entry.path().extension().string());
                                if (ext == ".pdf" || ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".gif") {
                                    latestFiles.insert(entry.path().string());
                                    latestList.push_back(entry.path().string());
                                }
                            }
                        }
                    }

                    lock();
                    if (latestFiles != knownFiles) {
                        knownFiles = latestFiles;
                        currentFiles = latestList;
                        bNeedsNotify = true;
                    }
                    unlock();
                } catch (...) {}
            }
            
            sleep(2000);
        }
    }

private:
    string folderPath;
    std::set<string> knownFiles;
    bool bNeedsNotify = false;
    vector<string> currentFiles;
};
