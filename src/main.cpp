#include "ofMain.h"
#include "ofApp.h"

static void resolveDataPathRoot() {
    std::vector<std::string> searchPaths = {
        ofFilePath::getAbsolutePath("data/"),
        ofFilePath::getAbsolutePath("../data/"),
        ofFilePath::join(ofFilePath::getCurrentExeDir(), "../../../../data/"),
        ofFilePath::join(ofFilePath::getCurrentExeDir(), "../../../data/"),
        ofFilePath::join(ofFilePath::getCurrentExeDir(), "../Resources/data/"),
        ofFilePath::join(ofFilePath::getCurrentExeDir(), "data/")
    };
    for (const auto& path : searchPaths) {
        std::string testFile = ofFilePath::join(path, "Shaders/convergence.frag");
        if (ofFile::doesFileExist(testFile)) {
            ofSetDataPathRoot(ofFilePath::addTrailingSlash(path));
            ofLogNotice("DataPath") << "Successfully resolved data path root to: " << ofToDataPath("", true);
            return;
        }
    }
    ofLogWarning("DataPath") << "Could not locate Shaders/convergence.frag in candidate search paths. Current data path: " << ofToDataPath("", true);
}

int main() {
    resolveDataPathRoot();
    ofGLFWWindowSettings settings;
    settings.setSize(1600, 900);
    settings.setPosition(ofVec2f(100, 100));
    settings.resizable = true;
    settings.title = "LOOP // Unified Visual Engine";
    auto mainWindow = ofCreateWindow(settings);

    settings.setSize(1280, 720);
    settings.setPosition(ofVec2f(100, 100)); // Will likely be moved by OS or user
    settings.resizable = true;
    settings.title = "Alchemy Live Drawing";
    settings.shareContextWith = mainWindow;
    auto alchemyWindow = ofCreateWindow(settings);

    auto app = make_shared<ofApp>();
    app->setWindows(mainWindow, alchemyWindow);

    ofRunApp(mainWindow, app);
    ofRunApp(alchemyWindow, app);
    ofRunMainLoop();
}
