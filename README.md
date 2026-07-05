# VjLoop

**VjLoop** is a high-performance, real-time live visuals engine built in C++ using [openFrameworks (v0.12.1)](https://openframeworks.cc/). Designed for live performances, the platform is transitioning to a hybrid architecture featuring both sequential plugin pipelines and a powerful new Node Graph rendering engine.

## 🚀 Features

* **Hybrid Architecture**: Toggle instantly between legacy sequential Plugin Mode and the new modular Node Graph engine via the `\` key.
* **AI-Powered Shader Generation**: Features a custom `AiManager` that interfaces with Google's Gemini API to dynamically write, compile, and execute custom GLSL fragment shaders on the fly based purely on your text prompts (e.g., *"A rotating neon magenta cube with grid lines"*).
* **Live Video Routing**: Natively pulls video from local files, system webcams, and external applications via **Syphon**.
* **Glitch Library Plugin**: Advanced pixel-sorting, motion masking, temporal slit-scanning, and 3D mesh displacement effects.
* **Alchemy Plugin**: A built-in digital drawing canvas with symmetry controls (horizontal/vertical mirroring) and customizable brushes.
* **Text Generator**: Real-time generative text rendering and manipulation.
* **Master Preview & GUI**: A draggable, resizable master output window with double-click fullscreen capabilities and a sleek, brutalist ImGui-powered Node Editor.

## 🛠️ Prerequisites

* **macOS** (Tested on macOS 15+)
* **openFrameworks v0.12.1** for macOS
* **Xcode** / Command Line Tools
* Addons required:
  * `ofxGui`
  * `ofxSyphon`

## ⚙️ Building & Running

1. Clone this repository into your openFrameworks `apps/myApps/` directory.
2. Ensure you have the `ofxSyphon` addon installed in your OF `addons` directory.
3. To enable AI shader generation, create a file named `api_key.txt` inside the `bin/data/` directory and paste your Gemini API key inside.
4. Compile the application using the OF Makefile system:
   ```bash
   make -j8
   ```
5. *(Required for Syphon)* Manually copy the Syphon framework into the app bundle:
   ```bash
   mkdir -p bin/VjLoop.app/Contents/Frameworks
   cp -r ../../../addons/ofxSyphon/libs/Syphon/lib/osx/Syphon.framework bin/VjLoop.app/Contents/Frameworks/
   ```
6. Run the application:
   ```bash
   make RunRelease
   ```

## ⌨️ Global Shortcuts

* `\` (Backslash): Toggle between Plugin Mode and Node Graph Mode.
* `` ` `` or `~` (Tilde): Toggle the Live Console overlay.
* `TAB`: Toggle the Node Editor GUI (Node Engine mode only).
* `SPACEBAR`: Global Stop.
* `Double-Click`: Toggle Fullscreen on the Master Preview.

*(See `shortcuts.txt` for specific plugin hotkeys).*

## 🧠 Architecture Overview

* **Node.h & NodeGraph.h**: The core of the new routing engine. Nodes communicate via `Pin` connections and push/pull textures from a global `DataPool`.
* **AiManager.cpp**: Handles asynchronous HTTP requests to the Gemini API via background `std::thread` to prevent freezing the main graphics loop, using `std::mutex` queues to safely compile the resulting GLSL shaders on the main thread.
* **PluginNodes.h**: Wrapper classes that allow the legacy plugins (Alchemy, Glitch, etc.) to function as individual nodes inside the Node Editor by overriding their input textures.

## 📜 License
This project is built for live creative coding and visual performances. Feel free to fork, modify, and extend the engine for your own shows.
