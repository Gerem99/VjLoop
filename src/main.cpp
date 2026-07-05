#include "ofMain.h"
#include "ofApp.h"

int main() {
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
