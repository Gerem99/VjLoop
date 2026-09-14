# LoopNode V2 (formerly VjLoop)

**LoopNode V2** is a high-performance, real-time live visuals engine built in C++ using [openFrameworks (v0.12.1)](https://openframeworks.cc/). Originally built as a sequential plugin pipeline, the engine has been entirely rewritten into a powerful, modular **Node Graph** architecture designed for live VJ performances and creative coding.

## 🚀 Features

* **Modular Node Engine**: A fully visual, brutalist node-based GUI. Connect cameras, videos, effects, and AI modules via an intuitive patch-cable system to build custom signal flows on the fly.
* **AI-Powered Shader Generation**: Interface with Google's Gemini API via the `AiGlslNode` to dynamically write, compile, and execute custom GLSL fragment shaders purely from text prompts.
* **Motion Analyzer & Masking**: Highly optimized, real-time OpenCV background subtraction (`accumulateWeighted`) and contour detection. Output motion-tracking integer signals or clean optical masks to drive other effects.
* **Generative "Alchemy" Engine**: A dedicated, multi-window generative drawing node ported directly from classic Alchemy. Features cascading solitaire brushes, physics ribbons, symmetry controls, and live dynamic window toggling.
* **Advanced Glitch & Feedback**: Native integrations for `Datamosh`, `Rutt Etra` 3D displacement, and custom Digital/Analog Glitch libraries (via `ofxPostGlitch`).
* **Hardware-Accelerated Mixing**: A 4-channel `MixNode` allowing complex opacity blending and composite multiplexing.
* **Syphon I/O**: Natively pull video from external applications (Resolume, MadMapper, VDMX) and push the final master output back out via Syphon.
* **Performance Profiler HUD**: Built-in visual performance monitoring. Press `P` to track real-time execution milliseconds per node.

## 🛠️ Prerequisites

* **macOS** (Tested on macOS 11+ / Apple Silicon)
* **openFrameworks v0.12.1** for macOS
* **Xcode** / Command Line Tools
* Addons required:
  * `ofxGui`
  * `ofxSyphon`
  * `ofxOpenCv` / `ofxCv`

## ⚙️ Building & Running

1. Clone this repository into your openFrameworks `apps/myApps/` directory.
2. Ensure you have the required addons installed in your OF `addons` directory.
3. *(Optional for AI)* To enable AI shader generation, create a file named `api_key.txt` inside the `data/` directory and paste your Gemini API key inside.
4. Compile the application using the OF Makefile system:
   ```bash
   make -j8
   ```
5. *(Required for Syphon)* Manually copy the Syphon framework into the app bundle:
   ```bash
   mkdir -p bin/VjLoopNode.app/Contents/Frameworks
   cp -r ../../../addons/ofxSyphon/libs/Syphon/lib/osx/Syphon.framework bin/VjLoopNode.app/Contents/Frameworks/
   ```
6. Run the application:
   ```bash
   make RunRelease
   ```

## ⌨️ Global Shortcuts

* `TAB`: Toggle the Node Editor GUI workspace.
* `P`: Toggle the real-time Dev Performance Profiler.
* `F1`: Toggle the Global Shortcuts / Help Overlay.
* `` ` `` or `~` (Tilde): Toggle the Live AI Console overlay.
* `SPACEBAR`: Global Stop.
* `Double-Click`: Toggle Fullscreen on the Master Preview.
* `Cmd+S` / `Ctrl+S`: Save the current node graph configuration to `graph_save.json`.

*(See the `F1` overlay for specific node-level and Alchemy live-drawing shortcuts).*

## 🧠 Architecture Overview

* **Node.h & NodeGraph.h**: The core of the routing engine. Nodes communicate via `Pin` connections and push/pull data from a global `DataPool`.
* **ofApp.cpp**: The main event loop, managing the dual-window setup (Master Preview + Alchemy Canvas) and routing global UI state.
* **AiManager.cpp**: Handles asynchronous HTTP requests to the Gemini API via background threads to prevent main-thread graphics stuttering.

## 📜 License
This project is built for live creative coding and visual performances. Feel free to fork, modify, and extend the engine for your own shows.
