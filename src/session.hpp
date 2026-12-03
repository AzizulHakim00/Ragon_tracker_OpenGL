#pragma once

#include <array>
#include <iosfwd>
#include <string>
#include <vector>

namespace ragon {

constexpr int seats = 12;
enum class Mode { Normal, Exam };
enum class State { Ready, Running, Paused, Finished };
enum class Signal { Editor, Browser, AiTitle, Idle };
enum class Application { VSCode, Chrome, Edge, Firefox, ChatGPT };
enum class Camera { Classroom, Workstation, FloorPlan, Faculty };
enum class Page { Signals, Review };

struct Observation {
    Signal signal;
    const char* process;
    const char* title;
    Application app;
    const char* matchedName = nullptr;
};

struct Interval {
    int from, to;
    Signal signal;
};

struct Session {
    Mode mode = Mode::Normal;
    State state = State::Ready;
    std::array<std::vector<Interval>, seats> logs{};
    int elapsed = 0;
    float pending = 0;

    void reset(Mode newMode);
    void toggle() { state == State::Running ? pause() : start(); }
    void start();
    void pause();
    void finish();
    void tick(float dt);

    Observation observation(int seat) const;
    int duration(int seat, Signal signal) const;
    int marks() const { return elapsed * seats; }
};

struct Demo {
    Session session;
    Camera camera = Camera::Classroom;
    Page page = Page::Signals;
    int selected = 5;
    int pipeline = -1;
    bool guided = false;
    bool held = false;
    float tour = 0;

    void reset(Mode mode);
    void beginTour();
    void tick(float dt);
};

const char* label(Mode mode);
const char* label(Application app);
const char* label(Signal signal);
const char* label(State state, Mode mode);
Observation example(Mode mode, int second, int seat);
std::string seatId(int seat);
std::string clockText(int seconds);
bool writeCsv(std::ostream& out, const Session& session, int seat);
bool writePdf(std::ostream& out, const Session& session, int seat);
bool selfTest();

}
