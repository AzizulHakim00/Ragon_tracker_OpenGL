#include "session.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string_view>

namespace ragon {

const char* label(Mode mode) { return mode == Mode::Exam ? "Exam" : "Normal"; }

const char* label(Application app) {
    switch (app) {
        case Application::VSCode: return "Visual Studio Code";
        case Application::Chrome: return "Google Chrome";
        case Application::Edge: return "Microsoft Edge";
        case Application::Firefox: return "Firefox";
        case Application::ChatGPT: return "ChatGPT";
    }
    return "";
}

const char* label(Signal signal) {
    switch (signal) {
        case Signal::Editor: return "Editor";
        case Signal::Browser: return "Browser";
        case Signal::AiTitle: return "AI name match";
        case Signal::Idle: return "Idle";
    }
    return "";
}

const char* label(State state, Mode mode) {
    switch (state) {
        case State::Ready: return "Ready";
        case State::Running: return "Running";
        case State::Paused: return "Paused";
        case State::Finished: return mode == Mode::Exam ? "Completed" : "Stopped";
    }
    return "";
}

std::string clockText(int seconds) {
    std::ostringstream result;
    result << std::setfill('0') << std::setw(2) << seconds / 3600 << ':'
           << std::setw(2) << seconds / 60 % 60 << ':' << std::setw(2) << seconds % 60;
    return result.str();
}

std::string seatId(int seat) {
    std::ostringstream result;
    result << "S-" << std::setfill('0') << std::setw(3) << seat + 1;
    return result.str();
}

namespace {
const char* matchAiName(std::string_view title) {
    static constexpr const char* names[]{"ChatGPT","Grok","Gemini","Claude","DeepSeek","Copilot",
                                         "OpenAI","Anthropic","Meta.ai"};
    const auto equal = [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); };
    for (const char* name : names) {
        const std::string_view keyword(name);
        if (std::search(title.begin(),title.end(),keyword.begin(),keyword.end(),equal) != title.end())
            return name;
    }
    return nullptr;
}

struct Browser {
    Application app;
    const char* process;
    const char* examTitle;
    const char* normalTitle;
};

constexpr Browser browsers[]{
    {Application::Edge,"msedge.exe","Reference sheet - Microsoft Edge","Project notes - Microsoft Edge"},
    {Application::Firefox,"firefox.exe","Reference sheet - Firefox","Project notes - Firefox"},
    {Application::Chrome,"chrome.exe","Reference sheet - Chrome","Project notes - Chrome"}
};

Observation browser(const Browser& app, const char* title) {
    const char* name = matchAiName(title);
    return {name ? Signal::AiTitle : Signal::Browser,app.process,title,app.app,name};
}
}

Observation example(Mode mode, int second, int seat) {
    const int offset = (seat * 3 + 5) % 10;
    const int moment = (second + offset) % 46;
    const Browser& foreground = browsers[seat%3];
    if (seat % 4 == 1 && moment >= 13 && moment < 23) {
        return browser(foreground,"ChatGPT - sample discussion");
    }
    if (seat % 4 == 2 && moment >= 22 && moment < 33) {
        return {Signal::Idle, "code.exe", "Workspace - Visual Studio Code", Application::VSCode};
    }
    if (moment >= 10 && moment < 33) {
        return browser(foreground,mode == Mode::Exam ? foreground.examTitle : foreground.normalTitle);
    }
    return {Signal::Editor, "code.exe",
            mode == Mode::Exam ? "exam_solution.cpp - VS Code" : "lab_notes.md - VS Code", Application::VSCode};
}

void Session::reset(Mode newMode) {
    *this = Session{};
    mode = newMode;
}

void Session::start() {
    if (state == State::Ready || state == State::Paused) state = State::Running;
}

void Session::pause() {
    if (state == State::Running) state = State::Paused;
}

void Session::finish() {
    if (state == State::Running || state == State::Paused) state = State::Finished;
}

void Session::tick(float dt) {
    if (state != State::Running) return;
    pending += dt;
    while (pending >= 1.0f) {
        pending -= 1.0f;
        for (int seat = 0; seat < seats; ++seat) {
            const Signal signal = example(mode, elapsed, seat).signal;
            auto& log = logs[seat];
            if (log.empty() || log.back().signal != signal) {
                log.push_back({elapsed, elapsed + 1, signal});
            } else {
                log.back().to = elapsed + 1;
            }
        }
        ++elapsed;
    }
}

Observation Session::observation(int seat) const {
    return example(mode, std::max(0, elapsed - 1), seat);
}

int Session::duration(int seat, Signal signal) const {
    int seconds = 0;
    for (const Interval& item : logs[seat]) {
        if (item.signal == signal) seconds += item.to - item.from;
    }
    return seconds;
}

void Demo::reset(Mode mode) {
    *this = Demo{};
    session.mode = mode;
}

void Demo::beginTour() {
    reset(Mode::Exam);
    guided = true;
}

void Demo::tick(float dt) {
    if (held) return;
    if (guided) {
        const auto crossed = [&](float threshold) { return tour < threshold && tour + dt >= threshold; };
        if (crossed(1)) camera = Camera::Faculty;
        if (crossed(4)) session.start();
        if (crossed(8)) camera = Camera::Workstation;
        if (crossed(24)) {
            selected = 6;
            camera = Camera::FloorPlan;
        }
        if (crossed(32)) session.pause();
        if (crossed(37)) {
            session.start();
            selected = 5;
            camera = Camera::Classroom;
        }
        if (crossed(51)) {
            session.finish();
            page = Page::Review;
            guided = false;
        }
        tour += dt;
    }
    session.tick(dt);
}

bool writeCsv(std::ostream& out, const Session& session, int seat) {
    out << "origin,seat,mode,begin_seconds,end_seconds,activity,process,sample_title,ai_name_match\r\n";
    for (const auto& item : session.logs[seat]) {
        const Observation obs = example(session.mode, item.from, seat);
        out << "SIMULATION," << seatId(seat) << ',' << label(session.mode) << ',' << item.from
            << ',' << item.to << ',' << label(item.signal) << ',' << obs.process << ',' << obs.title
            << ',' << (item.signal == Signal::AiTitle ? "yes" : "no") << "\r\n";
    }
    return static_cast<bool>(out);
}

namespace {
std::string pdfLiteral(const std::string& in) {
    std::string escaped;
    for (char ch : in) {
        if (ch == '(' || ch == ')' || ch == '\\') escaped += '\\';
        escaped += ch;
    }
    return escaped;
}
}

bool writePdf(std::ostream& out, const Session& session, int seat) {
    const auto& log = session.logs[seat];
    constexpr size_t rows = 29;
    const size_t pages = std::max(size_t{1}, (log.size() + rows - 1) / rows);
    std::vector<std::string> objects{
        "<< /Type /Catalog /Pages 2 0 R >>", "",
        "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>"
    };
    std::string kids;
    for (size_t page = 0; page < pages; ++page) {
        const std::string obj = std::to_string(objects.size() + 1);
        kids += obj + " 0 R ";
        objects.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] "
                          "/Resources << /Font << /F1 3 0 R >> >> /Contents "
                          + std::to_string(objects.size() + 2) + " 0 R >>");
        std::ostringstream body;
        const auto line = [&body](int y, int size, const std::string& value) {
            body << "BT /F1 " << size << " Tf 48 " << y << " Td (" << pdfLiteral(value) << ") Tj ET\n";
        };
        line(740, 23, "Rajon Tracker | Faculty review");
        line(714, 11, "SIMULATION - " + seatId(seat) + " - " + label(session.mode) + " mode");
        line(694, 11, "Recorded " + clockText(session.elapsed) + " | Idle " +
                       clockText(session.duration(seat, Signal::Idle)));
        line(674, 10, "Title matches are prompts for human review.");
        line(633, 12, "From - To         Activity / sample title");
        for (size_t i = page * rows; i < std::min(log.size(), (page + 1) * rows); ++i) {
            const Interval item = log[i];
            const Observation obs = example(session.mode, item.from, seat);
            line(611 - static_cast<int>(i % rows) * 18, 10,
                 clockText(item.from) + " - " + clockText(item.to) + "    " +
                 label(item.signal) + "   |   " + obs.title);
        }
        line(52, 9, "Synthetic session metadata  /  Page " + std::to_string(page + 1) +
                    " of " + std::to_string(pages));
        const std::string stream = body.str();
        objects.push_back("<< /Length " + std::to_string(stream.size()) + " >>\nstream\n" +
                          stream + "endstream");
    }
    objects[1] = "<< /Type /Pages /Count " + std::to_string(pages) + " /Kids [" + kids + "] >>";
    out << "%PDF-1.4\n";
    std::vector<std::streamoff> offsets;
    for (size_t i = 0; i < objects.size(); ++i) {
        offsets.push_back(out.tellp());
        out << i + 1 << " 0 obj\n" << objects[i] << "\nendobj\n";
    }
    const auto start = out.tellp();
    out << "xref\n0 " << offsets.size() + 1 << "\n0000000000 65535 f \n";
    for (auto offset : offsets) out << std::setw(10) << std::setfill('0') << offset << " 00000 n \n";
    out << "trailer\n<< /Size " << offsets.size() + 1 << " /Root 1 0 R >>\nstartxref\n" << start << "\n%%EOF\n";
    return static_cast<bool>(out);
}

bool selfTest() {
    const auto ai = example(Mode::Exam,14,5);
    if (ai.app != Application::Chrome || !ai.matchedName ||
        example(Mode::Exam,12,0).app != Application::Edge ||
        example(Mode::Exam,12,1).app != Application::Firefox) return false;
    if (!matchAiName("chatgpt - example") || matchAiName("reference sheet")) return false;
    Session sample;
    sample.tick(5);
    if (sample.elapsed != 0 || sample.state != State::Ready) return false;
    sample.start();
    sample.tick(.75f);
    sample.pause();
    sample.tick(20);
    if (sample.elapsed != 0 || sample.pending != .75f) return false;
    sample.start();
    sample.tick(.25f);
    if (sample.elapsed != 1 || sample.marks() != seats) return false;
    sample.tick(115);
    for (const auto& log : sample.logs) {
        int from = 0;
        for (const auto& item : log) {
            if (item.from != from || item.to <= from) return false;
            from = item.to;
        }
        if (from != sample.elapsed) return false;
    }
    if (sample.duration(5,Signal::AiTitle) == 0 || sample.duration(6,Signal::Idle) == 0) return false;
    sample.finish();
    sample.start();
    sample.tick(10);
    if (sample.state != State::Finished || sample.elapsed != 116) return false;
    std::ostringstream csv, pdf;
    if (!writeCsv(csv,sample,5) || csv.str().find("SIMULATION,S-006,Normal") == std::string::npos ||
        csv.str().find("ChatGPT") == std::string::npos) return false;
    if (!writePdf(pdf,sample,5) || pdf.str().find("%PDF-1.4") != 0 ||
        pdf.str().find("xref") == std::string::npos) return false;
    sample.reset(Mode::Exam);
    if (sample.mode != Mode::Exam || sample.state != State::Ready || !sample.logs[5].empty()) return false;

    Demo demo;
    demo.beginTour();
    for (int i = 0; i < 140; ++i) demo.tick(.1f);
    if (demo.camera != Camera::Workstation || demo.session.state != State::Running) return false;
    demo.held = true;
    const int before = demo.session.elapsed;
    demo.tick(4);
    if (demo.session.elapsed != before) return false;
    demo.held = false;
    for (int i = 0; i < 420; ++i) demo.tick(.1f);
    return demo.session.state == State::Finished && demo.page == Page::Review && !demo.guided &&
           demo.session.elapsed >= 41 && demo.session.elapsed <= 43;
}

}
