#include "session.hpp"

#include <cstring>
#include <iostream>

#ifndef RAGON_HEADLESS
#include "graphics.hpp"
#include <SDL.h>
#include <SDL_opengl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>
#endif

namespace ragon {
namespace {

#ifndef RAGON_HEADLESS

struct App {
    explicit App(SDL_Window* handle) : window(handle) {}

    SDL_Window* window;
    Demo demo;
    Classroom room;
    bool running = true;
    bool help = false;
    bool orbiting = false;
    float time = 0;
    float displayTime = 0;
    float noticeUntil = 0;
    std::string notice;

    void message(const std::string& value) {
        notice = value;
        noticeUntil = time+5.0f;
    }

    void manual() {
        demo.guided = false;
        demo.held = false;
    }

    void chooseMode(Mode mode) {
        const State s = demo.session.state;
        if (demo.session.mode == mode) return;
        if (s == State::Running || s == State::Paused) {
            message("Finish the current session before changing modes.");
            return;
        }
        demo.reset(mode);
        notice.clear();
    }

    void toggleSession() {
        if (demo.session.state == State::Finished) {
            message("Press R to open a new session.");
            return;
        }
        manual();
        demo.session.toggle();
    }

    void finish() {
        if (demo.session.state != State::Running && demo.session.state != State::Paused) return;
        manual();
        demo.session.finish();
        demo.page = Page::Review;
    }

    void tour() {
        if (demo.guided) {
            demo.held = !demo.held;
            return;
        }
        if (demo.session.state == State::Running || demo.session.state == State::Paused) {
            message("Finish the current session before starting the tour.");
            return;
        }
        demo.beginTour();
        notice.clear();
    }

    void select(int seat) {
        demo.selected = (seat+seats)%seats;
    }

    void exportReport(bool pdf) {
        if (demo.session.state != State::Finished || demo.session.logs[demo.selected].empty()) {
            message("Finish a session containing activity before exporting.");
            return;
        }
        const auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        const std::string name = "RajonTracker_" + seatId(demo.selected) + "_" +
                                 std::to_string(timestamp) + (pdf ? ".pdf" : ".csv");
        std::ofstream file(name,std::ios::binary);
        if (!file || !(pdf ? writePdf(file,demo.session,demo.selected) : writeCsv(file,demo.session,demo.selected))) {
            message("Export failed. Check whether the launch folder is writable.");
            return;
        }
        file.close();
        if (file.fail()) {
            message("Export failed while writing the file.");
            return;
        }
        message("Saved " + name);
    }

    Viewport viewport(int w, int h) const {
        const float scale = std::min(static_cast<float>(w)/canvasW,static_cast<float>(h)/canvasH);
        const int wide = static_cast<int>(canvasW*scale), high = static_cast<int>(canvasH*scale);
        return {(w-wide)/2,(h-high)/2,wide,high};
    }

    Point canvasPoint(int x, int y) const {
        int wide, high;
        SDL_GetWindowSize(window,&wide,&high);
        const Viewport vp = viewport(wide,high);
        if (vp.w == 0 || vp.h == 0) return {};
        return {(x-vp.x)*static_cast<float>(canvasW)/vp.w,
                (y-(high-vp.y-vp.h))*static_cast<float>(canvasH)/vp.h};
    }

    void click(int x, int y) {
        const auto [px,py] = canvasPoint(x,y);
        if (help) {
            help = false;
            return;
        }
        const auto hit = [&](Rect bounds) { return bounds.contains(px,py); };
        if (hit(normalButton)) chooseMode(Mode::Normal);
        else if (hit(examButton)) chooseMode(Mode::Exam);
        else if (hit(tourButton)) tour();
        else if (hit(signalTab)) demo.page = Page::Signals;
        else if (hit(reviewTab)) demo.page = Page::Review;
        else if (hit(prevButton)) select(demo.selected-1);
        else if (hit(nextButton)) select(demo.selected+1);
        else if (hit(beginButton)) toggleSession();
        else if (hit(finishButton)) finish();
        else if (demo.page == Page::Review && hit(csvButton)) exportReport(false);
        else if (demo.page == Page::Review && hit(pdfButton)) exportReport(true);
        else if (hit(scene)) {
            if (demo.camera == Camera::Faculty) return;
            float nearest = 18;
            int seat = demo.selected;
            for (int i = 0; i < seats; ++i) {
                const auto p = room.badges[i];
                if (!scene.contains(p.x-20,p.y-15) || !scene.contains(p.x+20,p.y+12)) continue;
                const float distance = std::hypot(p.x-px,p.y-py);
                if (distance >= nearest) continue;
                nearest = distance;
                seat = i;
            }
            select(seat);
        } else {
            for (int i = 0; i < 4; ++i) {
                if (hit(cameraButtons[i])) demo.camera = static_cast<Camera>(i);
            }
            for (int i = 0; i < 4; ++i) {
                if (hit(pipelineRect(i))) {
                    demo.pipeline = demo.pipeline == i ? -1 : i;
                    if (i == 3) demo.page = Page::Review;
                }
            }
        }
    }

    void key(SDL_Keycode keycode) {
        if (keycode == SDLK_h) {
            help = !help;
            return;
        }
        if (keycode == SDLK_ESCAPE) {
            if (help) help = false; else running = false;
            return;
        }
        if (help) return;
        switch (keycode) {
            case SDLK_1: chooseMode(Mode::Normal); break;
            case SDLK_2: chooseMode(Mode::Exam); break;
            case SDLK_3: demo.camera = Camera::Classroom; break;
            case SDLK_4: demo.camera = Camera::Workstation; break;
            case SDLK_5: demo.camera = Camera::FloorPlan; break;
            case SDLK_6: demo.camera = Camera::Faculty; break;
            case SDLK_c: demo.camera = static_cast<Camera>((static_cast<int>(demo.camera)+1)%4); break;
            case SDLK_RIGHT: select(demo.selected+1); break;
            case SDLK_LEFT: select(demo.selected-1); break;
            case SDLK_TAB: demo.page = demo.page == Page::Signals ? Page::Review : Page::Signals; break;
            case SDLK_SPACE: toggleSession(); break;
            case SDLK_RETURN: case SDLK_KP_ENTER: finish(); break;
            case SDLK_f: tour(); break;
            case SDLK_r: demo.reset(demo.session.mode); notice.clear(); break;
            case SDLK_e: exportReport(false); break;
            case SDLK_p: exportReport(true); break;
            default: break;
        }
    }

    void input() {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
            else if (event.type == SDL_KEYDOWN && !event.key.repeat) key(event.key.keysym.sym);
            else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT)
                click(event.button.x,event.button.y);
            else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT) {
                const auto p = canvasPoint(event.button.x,event.button.y);
                orbiting = !help && scene.contains(p.x,p.y);
            } else if ((event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_RIGHT) ||
                       (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
                orbiting = false;
            } else if (event.type == SDL_MOUSEMOTION && orbiting && !help) {
                room.orbit(static_cast<float>(event.motion.xrel),static_cast<float>(event.motion.yrel));
            } else if (event.type == SDL_MOUSEWHEEL && !help) {
                int x, y;
                SDL_GetMouseState(&x,&y);
                const auto p = canvasPoint(x,y);
                if (scene.contains(p.x,p.y))
                    room.zoom(static_cast<float>(event.wheel.y)*(event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.f : 1.f));
            }
        }
    }

    void tick(float dt) {
        time += dt;
        if (!demo.held) displayTime += dt;
        demo.tick(dt);
        room.update(demo,dt);
    }

    void render() {
        int wide, high;
        SDL_GL_GetDrawableSize(window,&wide,&high);
        const Viewport vp = viewport(wide,high);
        if (vp.w == 0 || vp.h == 0) return;
        glClearColor(.064f,.148f,.150f,1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        drawBackdrop(demo,vp);
        room.draw(demo,vp,displayTime);
        drawOverlay(demo,room,vp,displayTime,help,time < noticeUntil ? notice : "");
    }

    bool snapshot(const char* filename) {
        int wide, high;
        SDL_GL_GetDrawableSize(window,&wide,&high);
        if (wide <= 0 || high <= 0) return false;
        std::vector<unsigned char> pixels(wide*high*3);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,wide,high,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        std::ofstream out(filename,std::ios::binary);
        out << "P6\n" << wide << ' ' << high << "\n255\n";
        for (int y = high-1; y >= 0; --y) {
            out.write(reinterpret_cast<const char*>(pixels.data()+y*wide*3),wide*3);
        }
        return static_cast<bool>(out);
    }
};

bool verifyGraphics(App& app, bool screenshots) {
    const auto draw = [&app](const char* name) {
        app.render();
        if (name && !app.snapshot(name)) return false;
        SDL_GL_SwapWindow(app.window);
        return glGetError() == GL_NO_ERROR;
    };
    for (int i = 0; i < 15; ++i) app.tick(.05f);
    if (!draw(screenshots ? "classroom.ppm" : nullptr)) return false;
    int wide, high;
    SDL_GetWindowSize(app.window, &wide, &high);
    const Viewport vp = app.viewport(wide,high);
    const Point badge = app.room.badges[0];
    app.click(vp.x+static_cast<int>(badge.x*vp.w/canvasW),
              high-vp.y-vp.h+static_cast<int>(badge.y*vp.h/canvasH));
    if (app.demo.selected != 0) return false;
    app.key(SDLK_f);
    constexpr std::array<int,7> moments{3,6,12,20,29,34,52};
    int tick = 0;
    for (const int moment : moments) {
        for (; tick < moment*20; ++tick) app.tick(.05f);
        const char* name = nullptr;
        if (moment==3 && app.demo.camera != Camera::Faculty) return false;
        if (screenshots && moment==3) name="faculty-camera.ppm";
        if (screenshots && moment==12) name="workstation.ppm";
        if (moment==20) {
            const auto obs = app.demo.session.observation(app.demo.selected);
            if (app.demo.camera != Camera::Workstation || obs.app != Application::Chrome ||
                obs.signal != Signal::AiTitle) return false;
            if (screenshots) name="workstation-chatgpt.ppm";
        }
        if (screenshots && moment==29) name="floor-plan.ppm";
        if (screenshots && moment==52) name="faculty-review.ppm";
        if (!draw(name)) return false;
    }
    if (app.demo.session.state != State::Finished || app.demo.page != Page::Review) return false;
    app.key(SDLK_6);
    for (int i = 0; i < 24; ++i) app.tick(.05f);
    const auto settled = app.room.pose;
    for (int i = 0; i < 140; ++i) app.tick(.05f);
    const auto after = app.room.pose;
    if (settled.x != after.x || settled.y != after.y || settled.z != after.z ||
        settled.yaw != after.yaw || settled.pitch != after.pitch || settled.zoom != after.zoom) return false;
    const float heading = app.room.pose.yaw;
    app.room.orbit(40,0);
    app.room.update(app.demo,.05f);
    if (app.demo.camera != Camera::Faculty || app.room.pose.yaw <= heading || !draw(nullptr)) return false;
    if (screenshots) {
        std::ofstream csv("sample-report.csv",std::ios::binary), pdf("sample-report.pdf",std::ios::binary);
        if (!writeCsv(csv,app.demo.session,app.demo.selected) || !writePdf(pdf,app.demo.session,app.demo.selected))
            return false;
    }
    app.key(SDLK_h);
    if (!app.help || !draw(nullptr)) return false;
    app.key(SDLK_ESCAPE);
    if (app.help || !app.running) return false;
    return true;
}

int desktop(bool test, bool screenshots) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << SDL_GetError() << '\n';
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;
    for (int samples : {4,0}) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,samples > 0 ? 1 : 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,samples);
        window = SDL_CreateWindow("Rajon Tracker | Classroom Demonstration", SDL_WINDOWPOS_CENTERED,
            SDL_WINDOWPOS_CENTERED,1280,800,SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
        if (!window) continue;
        context = SDL_GL_CreateContext(window);
        if (context) break;
        SDL_DestroyWindow(window);
        window = nullptr;
    }
    if (!context) {
        std::cerr << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(window,800,500);
    SDL_GL_SetSwapInterval(1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    initFont();
    App app(window);
    bool ok = true;
    if (test) {
        ok = verifyGraphics(app,screenshots);
        std::cout << (ok ? "OpenGL classroom demonstration passed.\n" : "OpenGL verification failed.\n");
    } else {
        auto last = std::chrono::steady_clock::now();
        while (app.running) {
            app.input();
            const auto now = std::chrono::steady_clock::now();
            app.tick(std::min(.1f,std::chrono::duration<float>(now-last).count()));
            last = now;
            app.render();
            SDL_GL_SwapWindow(window);
            SDL_Delay(1);
        }
    }
    unloadFont();
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}
#endif

}
}

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1],"--self-test") == 0) {
        const bool ok = ragon::selfTest();
        std::cout << (ok ? "Session and reports passed.\n" : "Session verification failed.\n");
        return ok ? 0 : 1;
    }
#ifndef RAGON_HEADLESS
    if (argc == 1) return ragon::desktop(false,false);
    if (argc == 2 && std::strcmp(argv[1],"--smoke-test") == 0) return ragon::desktop(true,false);
    if (argc == 2 && std::strcmp(argv[1],"--snapshots") == 0) return ragon::desktop(true,true);
    std::cerr << "Usage: ragon_tracker [--self-test | --smoke-test | --snapshots]\n";
#else
    std::cerr << "Usage: ragon_tracker --self-test\n";
#endif
    return 2;
}
