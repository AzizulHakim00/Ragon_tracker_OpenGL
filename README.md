# Rajon Tracker OpenGL

An interactive C++17 and SDL2/OpenGL classroom demonstration of the Rajon Tracker presentation. The cutaway lab has 12 selectable student workstations, a walking and gesturing teacher, animated workstation screens, and a live session monitor.

![Workstation view with Chrome and ChatGPT highlighted](docs/workstation-chatgpt.webp)

[Faculty camera preview](docs/faculty-camera.webp) · [Faculty review preview](docs/faculty-review.webp)

## Run the presentation

1. Launch the app and press **F** or click **Guided demo**. The roughly 51-second tour chooses Exam mode, starts the session, shows the selected workstation's signals and an AI-name match, illustrates an idle workstation, pauses and resumes the session, and completes it.
2. The **Faculty review** tab opens automatically. It shows the selected seat's activity timeline, intervals, and title-match duration. Use the arrows or classroom seat markers to inspect another seat.
3. Click **Export PDF** or **Export CSV**. The report for the selected seat is saved to the folder from which you launched the app. The CSV opens in Excel.

Each workstation uses scripted foreground processes and titles. The local pipeline samples simulated observations once per second, highlights recognized AI names in synthetic browser titles, and combines consecutive observations into intervals in memory. The app does not read real device activity or connect to the production tracker. The device panel highlights the foreground app and the ChatGPT tab separately. Chrome, Edge, Firefox, and VS Code appear as simulated apps. A title match is contextual evidence for human review.

To explore without the tour, select **Normal** or **Exam**, start the session, then pause, resume, or complete it with the controls below the classroom. The **Overview**, **Workstation**, **Floor plan**, and **Faculty** cameras ease into fixed views and share the current session. The teacher walks across the Faculty view. Right-drag inside the scene to orbit and scroll to zoom.

## Build and run

### Windows (MSYS2 UCRT64)

Open the **MSYS2 UCRT64** terminal and run these commands.

```bash
pacman -S --needed git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2
git clone https://github.com/AzizulHakim00/Ragon_tracker_OpenGL.git
cd Ragon_tracker_OpenGL
g++ -std=c++17 -O2 src/main.cpp src/session.cpp src/classroom.cpp src/interface.cpp \
    $(sdl2-config --cflags --libs) -lopengl32 -o ragon_tracker.exe
./ragon_tracker.exe
```

Keep the UCRT64 terminal open when launching so Windows can locate the SDL2 runtime DLL.

### Ubuntu or Debian

```bash
sudo apt install build-essential cmake libsdl2-dev libgl-dev
git clone https://github.com/AzizulHakim00/Ragon_tracker_OpenGL.git
cd Ragon_tracker_OpenGL
cmake -S . -B build
cmake --build build
./build/ragon_tracker
```

## Controls

| Input | Action |
| --- | --- |
| F | Start, pause, or resume the guided exam |
| 1 / 2 | Choose Normal or Exam mode |
| Space | Start, pause, or resume a manual session |
| Enter | Stop a Normal session or complete an Exam session |
| C or 3 / 4 / 5 / 6 | Cycle cameras or choose Overview, Workstation, Floor plan, or Faculty |
| Right-drag / scroll | Orbit or zoom inside the classroom |
| Click a seat or use ← / → | Change the selected workstation |
| Tab | Switch Device signals and Faculty review |
| E / P | Export CSV / PDF after finishing the session |
| R | Reset the current session |
| H / Esc | Show controls / close the overlay or exit |
| Click a pipeline stage | Show how the stage handles simulated metadata |

## Verification

```bash
ctest --test-dir build --output-on-failure
./build/ragon_tracker --smoke-test
```

The session test covers observation intervals, title matching, idle duration, pause/resume, normal and exam state transitions, and report generation. The graphical test opens an OpenGL context, checks seat selection and orbit controls, runs the guided tour, renders the camera and review states, and checks for OpenGL errors. On Linux with SDL's offscreen driver and Mesa, run the graphical test with `SDL_VIDEODRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1`.

To build the session test without graphics dependencies, configure CMake with `-DRAGON_HEADLESS=ON`.
