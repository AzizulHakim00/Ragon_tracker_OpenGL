#pragma once

#include "session.hpp"
#include <array>
#include <string_view>

namespace ragon {

constexpr int canvasW = 1440, canvasH = 900;

struct Color { float r, g, b, a = 1; };
constexpr Color rgb(unsigned hex) {
    return {static_cast<float>(hex >> 16) / 255, static_cast<float>((hex >> 8) & 255) / 255,
            static_cast<float>(hex & 255) / 255};
}
constexpr Color ink = rgb(0x122E31), muted = rgb(0x4B6666), teal = rgb(0x007D78);
constexpr Color line = rgb(0xCCDFD8), paper = rgb(0xFDFDF9), white = rgb(0xFFFFFF);
constexpr Color pale = rgb(0xEAF4EF), amber = rgb(0xB7582B), slate = rgb(0x718784);

struct Rect {
    float x, y, w, h;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
struct Point { float x = -1, y = -1; };
struct Viewport { int x, y, w, h; };

constexpr Rect scene{43, 203, 914, 479};
constexpr Rect normalButton{1094, 37, 98, 37}, examButton{1195, 37, 88, 37}, tourButton{1295, 37, 103, 37};
constexpr Rect cameraButtons[]{{537, 156, 129, 33}, {674, 156, 139, 33}, {821, 156, 134, 33}};
constexpr Rect signalTab{1000, 157, 184, 34}, reviewTab{1191, 157, 205, 34};
constexpr Rect beginButton{78, 723, 129, 36}, finishButton{214, 723, 120, 36};
constexpr Rect prevButton{1304, 236, 37, 31}, nextButton{1348, 236, 37, 31};
constexpr Rect csvButton{1013, 689, 170, 38}, pdfButton{1190, 689, 180, 38};

struct CameraPose { float x, y, z, yaw, pitch, zoom; };
struct Classroom {
    CameraPose pose{-.12f, 1.36f, .04f, 39, 34, 26.5f};
    std::array<Point, seats> badges{};
    void update(Camera camera, int selected, float dt);
    void draw(const Demo& demo, Viewport viewport, float seconds);
};

Color signalColor(Signal signal);
Rect pipelineRect(int i);
float width(std::string_view text, float size, bool bold = false);
void initFont();
void unloadFont();
void useCanvas(Viewport vp);
void fill(Rect r, Color c);
void rounded(Rect r, float radius, Color c);
void panel(Rect r, float radius, Color c = paper);
void stroke(float x, float y, float x2, float y2, Color c, float thickness = 1);
void dot(float x, float y, float radius, Color c);
void ring(float x, float y, float radius, Color c, float thickness = 1);
void textAt(float x, float baseline, std::string_view text, float size, Color color = ink, bool bold = false);
void centered(float x, float baseline, std::string_view text, float size, Color color = ink, bool bold = false);
void button(Rect r, std::string_view label, bool active = false, bool enabled = true);
void drawBackdrop(const Demo& demo, Viewport vp);
void drawOverlay(const Demo& demo, const Classroom& room, Viewport vp, float time,
                 bool help, std::string_view notice);

}
