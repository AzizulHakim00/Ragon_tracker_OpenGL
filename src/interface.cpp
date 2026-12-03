#include "graphics.hpp"
#include "font_atlas.hpp"
#include "app_icons.hpp"

#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace ragon {
namespace {

constexpr float pi = 3.14159265358979323846f;
constexpr Color background = rgb(0xECF1EF), header = rgb(0x102D33), light = rgb(0xA4CCC0);
constexpr Color field = rgb(0xF0F6F1), blue = rgb(0x2F6C89), green = rgb(0x398566);
GLuint atlas = 0, appAtlas = 0;

std::vector<unsigned char> decodeBase64(std::string_view encoded) {
    constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::vector<unsigned char> bytes;
    bytes.reserve(encoded.size()*3/4);
    unsigned int buffer = 0;
    int bits = 0;
    for (char c : encoded) {
        const auto n = alphabet.find(c);
        if (n == std::string_view::npos) break;
        buffer = (buffer<<6)|static_cast<unsigned int>(n);
        bits += 6;
        if (bits < 8) continue;
        bits -= 8;
        bytes.push_back(static_cast<unsigned char>(buffer>>bits));
    }
    return bytes;
}

void color(Color c) { glColor4f(c.r,c.g,c.b,c.a); }
void clipText(float x, float y, std::string value, float maxWidth, float size, Color c) {
    if (width(value,size) > maxWidth) {
        while (!value.empty() && width(value+"...",size) > maxWidth) value.pop_back();
        value += "...";
    }
    textAt(x,y,value,size,c);
}

const char* pipelineTitles[] = {"Sample metadata","Classify titles","Store intervals","Review & export"};
const char* pipelineNotes[] = {"Foreground process and title","Categories and AI-name matches",
                               "Local session event history","Timeline, PDF and CSV"};
const char* pipelineDetails[] = {"Synthetic foreground observations are sampled once per simulated second.",
                                 "A keyword match highlights a visible AI name for faculty review.",
                                 "Consecutive observations merge into time intervals for each workstation.",
                                 "Faculty inspect the activity timeline and export the selected workstation."};

void tag(float x, float y, std::string_view title, Color foreground, Color backgroundColor) {
    const float wide = width(title,12,true)+22;
    rounded({x,y,wide,24},12,backgroundColor);
    centered(x+wide/2,y+16,title,12,foreground,true);
}

void darkButton(Rect r, std::string_view title, bool active) {
    rounded(r,8,active ? rgb(0xD9F1DC) : rgb(0x235251));
    centered(r.x+r.w/2,r.y+24,title,14,active ? header : white,true);
}

void leftChrome(const Demo& demo) {
    panel({42,145,916,626},16);
    fill(scene,rgb(0xE9F1E8));
    for (int i = 0; i < 17; ++i) {
        const float y = scene.y + scene.h*i/17.0f;
        fill({scene.x,y,scene.w,scene.h/17.0f+1},
             rgb(0xEAF2EF - static_cast<unsigned>(i) * 0x010101));
    }
    textAt(67,179,"Classroom",24,ink,true);
    const char* names[] = {"Overview","Workstation","Floor plan","Faculty"};
    for (int i = 0; i < 4; ++i)
        button(cameraButtons[i],names[i],static_cast<int>(demo.camera) == i);
    stroke(42,683,958,683,line);
    const State s = demo.session.state;
    const std::string_view action = s==State::Running ? "Pause" : s==State::Paused ? "Resume" : "Start session";
    textAt(78,711,"SESSION CONTROLS",11,muted,true);
    button(beginButton, action, true, s != State::Finished);
    button(finishButton, demo.session.mode==Mode::Exam ? "Complete exam" : "Stop session",
           false,s==State::Running || s==State::Paused);
    stroke(356,701,356,749,line);
    textAt(378,712,"SESSION TIMER",11,muted,true);
    textAt(378,747,clockText(demo.session.elapsed),27,ink,true);
    stroke(537,701,537,749,line);
    textAt(559,712,"MODE",11,muted,true);
    textAt(559,744,label(demo.session.mode),20,ink,true);
    stroke(674,701,674,749,line);
    textAt(696,712,"SESSION STATE",11,muted,true);
    dot(702,738,4.5f,s==State::Running ? green : s==State::Paused ? amber : slate);
    textAt(716,744,label(s,demo.session.mode),18,ink,true);
}

void panelHeader(const Demo& demo) {
    panel({986,145,412,626},16);
    button(signalTab,"Device signals",demo.page == Page::Signals);
    button(reviewTab,"Faculty review",demo.page == Page::Review);
    stroke(987,202,1397,202,line);
    textAt(1014,230,"SELECTED WORKSTATION",12,muted,true);
    textAt(1012,261,seatId(demo.selected),29,ink,true);
    button(prevButton,"<");
    button(nextButton,">");
}

void signalRow(float y, std::string_view name, std::string value, bool highlight = false) {
    rounded({1013,y,357,43},7,highlight ? rgb(0xF8EBDE) : field);
    if (highlight) fill({1014,y+7,2,29},amber);
    textAt(1027,y+15,name,11,muted,true);
    clipText(1027,y+35,value,324,16,highlight ? amber : ink);
}

void applications(const Observation& obs, bool sampled) {
    constexpr Application apps[]{Application::VSCode,Application::Chrome,Application::Edge,
                                 Application::Firefox,Application::ChatGPT};
    constexpr std::string_view names[]{"VS Code","Chrome","Edge","Firefox","ChatGPT"};
    textAt(1014,311,"APPLICATIONS IN THE DEMO",11,muted,true);
    for (int i=0; i<5; ++i) {
        const float x = 1013.f+i*72;
        const bool chat = apps[i] == Application::ChatGPT;
        const bool active = sampled && (chat ? obs.signal == Signal::AiTitle : obs.app == apps[i]);
        rounded({x,321,69,48},8,active ? (chat ? rgb(0xDBA57E) : rgb(0x8DBDB0)) : line);
        rounded({x+1,322,67,46},7,active ? (chat ? rgb(0xFAEEE3) : rgb(0xDFF0EC)) : paper);
        appIcon(apps[i],x+22,323,0,25);
        centered(x+34.5f,361,names[i],11,active ? ink : muted,true);
    }
}

void signals(const Demo& demo, float seconds) {
    const auto& session = demo.session;
    const State state = session.state;
    const bool sampled = session.elapsed > 0;
    const bool streaming = state == State::Running && !demo.held;
    const auto obs = session.observation(demo.selected);
    const auto& history = session.logs[demo.selected];
    const Color signal = sampled ? signalColor(obs.signal) : slate;
    const std::string_view status = sampled ? label(obs.signal) : "Waiting for first sample";
    tag(1014,270,status,signal,obs.matchedName && sampled ? rgb(0xF8EBDE) : pale);
    const std::string_view stream = streaming ? "LIVE" : state == State::Ready ? "STANDBY" :
                                    state == State::Finished ? "COMPLETE" : "PAUSED";
    dot(1289,282,3.6f,streaming ? green : slate);
    if (streaming) {
        const float phase = std::fmod(seconds,1.f);
        ring(1289,282,4+phase*5,{green.r,green.g,green.b,.76f*(1-phase)});
    }
    textAt(1301,286,stream,12,streaming ? green : muted,true);

    applications(obs,sampled);
    rounded({1013,379,357,43},7,field);
    textAt(1027,394,"FOREGROUND APP",11,muted,true);
    if (sampled) {
        textAt(1027,414,label(obs.app),16,ink,true);
        const auto process = std::string_view(obs.process);
        textAt(1357-width(process,12),411,process,12,muted);
    } else {
        textAt(1027,414,"Waiting for session",16,ink);
    }
    const bool browser = sampled && obs.app != Application::VSCode;
    signalRow(427,browser ? "BROWSER TAB TITLE" : "WINDOW TITLE",sampled ? obs.title : "Waiting for session");
    signalRow(475,"AI NAME IN TITLE",sampled && obs.matchedName ? std::string(obs.matchedName)+" keyword matched" : "No title match",
              sampled && obs.matchedName);
    const int idle = session.duration(demo.selected,Signal::Idle);
    const auto metric = [&](float x, float w, std::string_view name, int value, Color c) {
        rounded({x,530,w,56},7,field);
        textAt(x+12,548,name,11,muted,true);
        textAt(x+12,575,clockText(value),21,c,true);
    };
    metric(1013,173,"ACTIVE TIME",session.elapsed-idle,ink);
    metric(1194,176,"IDLE TIME",idle,idle > 0 ? amber : ink);

    textAt(1014,614,"Recent activity",17,ink,true);
    const std::string count = std::to_string(session.marks())+" room samples";
    textAt(1370-width(count,12),614,count,12,muted);
    rounded({1014,629,356,21},5,pale);
    const int window = 24;
    const int start = std::max(0,session.elapsed-window);
    const float step = 356.f/window;
    for (int i = 0; i < window; ++i) {
        fill({1014+i*step,634,step-2,11},line);
    }
    for (const auto item : history) {
        const int begin = std::max(start,item.from);
        for (int tick = begin; tick < item.to; ++tick)
            fill({1014+(tick-start)*step,632,step-2,15},signalColor(item.signal));
    }
    textAt(1014,671,clockText(start),12,muted);
    const auto latest = clockText(session.elapsed);
    textAt(1370-width(latest,12),671,latest,12,muted);
    stroke(1014,688,1370,688,line);
    textAt(1014,712,"Synthetic metadata only",14,ink,true);
    textAt(1014,736,"Title highlights are for faculty review.",13,muted);
}

void review(const Demo& demo) {
    const auto& s = demo.session;
    const auto& log = s.logs[demo.selected];
    const auto duration = [&](Signal signal) { return s.duration(demo.selected,signal); };
    rounded({1013,287,170,69},8,field);
    rounded({1190,287,180,69},8,field);
    textAt(1027,309,"ACTIVE TIME",11,muted,true);
    textAt(1027,338,clockText(s.elapsed-duration(Signal::Idle)),20,ink,true);
    textAt(1205,309,"AI-NAME MATCH TIME",11,muted,true);
    textAt(1205,338,std::to_string(duration(Signal::AiTitle))+" s",20,amber,true);
    textAt(1013,388,"Activity timeline",20,ink,true);
    if (s.state == State::Finished) tag(1274,366,"COMPLETE",green,pale);
    rounded({1014,408,356,19},5,pale);
    for (const auto item : log) {
        fill({1014+356.0f*item.from/s.elapsed,408,356.0f*(item.to-item.from)/s.elapsed,19},signalColor(item.signal));
    }
    textAt(1014,449,"00:00:00",11,muted);
    const std::string time = clockText(s.elapsed);
    textAt(1370-width(time,11),449,time,11,muted);
    const Signal kinds[]{Signal::Editor,Signal::Browser,Signal::AiTitle,Signal::Idle};
    float x = 1019;
    for (const auto kind : kinds) {
        dot(x,470,4,signalColor(kind));
        textAt(x+9,474,label(kind),11,muted);
        x += width(label(kind),11)+23;
    }
    stroke(1014,491,1370,491,line);
    textAt(1014,518,"Recent intervals",16,ink,true);
    if (log.empty()) textAt(1014,547,"Start a session to populate the timeline.",14,muted);
    const size_t first = log.size() > 4 ? log.size()-4 : 0;
    for (size_t i = first; i < log.size(); ++i) {
        const auto item = log[i];
        const float y = 543+27*static_cast<float>(i-first);
        if (item.signal == Signal::AiTitle) rounded({1013,y-19,357,24},5,rgb(0xF8EBDE));
        dot(1022,y-4,4,signalColor(item.signal));
        textAt(1031,y,label(item.signal),13,ink,true);
        textAt(1184,y,clockText(item.from)+" - "+clockText(item.to),12,muted);
    }
    textAt(1014,668,"AI title matches are for human review.",13,muted);
    const bool ready = s.state == State::Finished && !log.empty();
    button(csvButton,"Export CSV",false,ready);
    button(pdfButton,"Export PDF",true,ready);
    textAt(1014,748,ready ? "Exports contain synthetic metadata for this seat." :
                          "Finish the session to export its activity.",12,muted);
}

void icon(int i, float x, float y, Color c) {
    switch (i) {
        case 0:
            rounded({x-10,y-8,20,13},2,c);
            rounded({x-8,y-6,16,9},1,pale);
            stroke(x,y+5,x,y+8,c,1.5f);
            stroke(x-5,y+8,x+5,y+8,c,1.5f);
            break;
        case 1:
            for (int j = 0; j < 3; ++j) {
                stroke(x-8,y-6+j*6,x+8,y-6+j*6,c,1);
                dot(x-3+j*3,y-6+j*6,2.5f,c);
            }
            break;
        case 2:
            for (int j = 0; j < 3; ++j) {
                rounded({x-9,y-9+j*6,18,4},2,c);
                dot(x+5,y-7+j*6,1,white);
            }
            break;
        default:
            rounded({x-8,y-10,16,20},2,c);
            for (int j = 0; j < 3; ++j) stroke(x-4,y-5+j*5,x+4,y-5+j*5,white);
    }
}

void pipeline(const Demo& demo, float seconds) {
    panel({42,790,1356,85},15);
    textAt(64,819,"LOCAL PIPELINE",12,teal,true);
    textAt(64,844,"Synthetic metadata",14,ink,true);
    stroke(224,807,224,858,line);
    const int current = demo.session.state == State::Finished ? 3 :
        demo.session.state == State::Running ? static_cast<int>(seconds*2)%3 : -1;
    for (int i = 0; i < 4; ++i) {
        const Rect cell = pipelineRect(i);
        const bool chosen = i == demo.pipeline || i == current;
        const Color c = chosen ? teal : muted;
        if (chosen) rounded(cell,9,pale);
        dot(cell.x+25,cell.y+25,18,rgb(0xDFEEE6));
        icon(i,cell.x+25,cell.y+25,c);
        textAt(cell.x+53,cell.y+24,pipelineTitles[i],15,ink,true);
        textAt(cell.x+53,cell.y+42,pipelineNotes[i],11,muted);
        if (i < 3) {
            stroke(cell.x+cell.w+3,831,cell.x+cell.w+15,831,slate);
            stroke(cell.x+cell.w+11,827,cell.x+cell.w+15,831,slate);
            stroke(cell.x+cell.w+11,835,cell.x+cell.w+15,831,slate);
        }
    }
}

const char* sceneCaption(const Demo& demo) {
    if (demo.held) return "GUIDED DEMO PAUSED";
    if (!demo.guided) return demo.session.state==State::Finished ? "SESSION COMPLETE" : "CLASSROOM SIMULATION";
    if (demo.tour < 4) return "GUIDED DEMO / FACULTY SETUP";
    if (demo.tour < 10) return "GUIDED DEMO / START EXAM";
    if (demo.tour < 16) return "GUIDED DEMO / DEVICE SIGNALS";
    if (demo.tour < 24) return "GUIDED DEMO / TITLE MATCH";
    if (demo.tour < 32) return "GUIDED DEMO / IDLE WORKSTATION";
    if (demo.tour < 37) return "GUIDED DEMO / PAUSED SESSION";
    return "GUIDED DEMO / RESUMED SESSION";
}

void controls() {
    fill({0,0,canvasW,canvasH},{.04f,.12f,.12f,.67f});
    panel({400,181,640,535},19);
    textAt(436,232,"Demonstration controls",30,ink,true);
    const char* keys[]{"F","Space","1 / 2","C / 3-6","Left / Right","Enter","Tab","E / P","R","H / Esc"};
    const char* actions[]{"Start or pause the guided exam showcase","Start, pause, or resume a manual session",
                          "Choose Normal or Exam mode","Cycle or choose a classroom camera",
                          "Select a workstation, or click its seat number","Stop or complete the session",
                          "Switch device signals and faculty review","Export CSV or PDF after finishing",
                          "Reset to a new session in the current mode","Close this panel. Esc exits when the panel is closed."};
    for (int i = 0; i < 10; ++i) {
        const float y = 258.f+41*i;
        if (i%2 == 0) rounded({430,y,580,35},6,pale);
        textAt(444,y+23,keys[i],15,teal,true);
        textAt(561,y+23,actions[i],15,ink);
    }
    textAt(436,697,"Right-drag to orbit. Scroll inside the classroom to zoom.",13,muted);
}

}

Color signalColor(Signal signal) {
    switch (signal) {
        case Signal::Editor: return green;
        case Signal::Browser: return blue;
        case Signal::AiTitle: return amber;
        case Signal::Idle: return slate;
    }
    return teal;
}

Rect pipelineRect(int i) { return {239.f+i*285,807,262,50}; }

void initFont() {
    std::vector<unsigned char> pixels;
    pixels.reserve(font::width*font::height);
    for (const auto run : decodeBase64(font::encoded))
        pixels.insert(pixels.end(),(run&15)+1,static_cast<unsigned char>((run>>4)*17));
    const auto upload = [](GLuint& texture, GLint format, int w, int h, const unsigned char* data) {
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,format,GL_UNSIGNED_BYTE,data);
    };
    upload(atlas,GL_ALPHA,font::width,font::height,pixels.data());
    const auto palette = decodeBase64(icons::palette);
    const auto indices = decodeBase64(icons::indices);
    pixels.clear();
    pixels.reserve(indices.size()*4);
    for (const auto index : indices)
        pixels.insert(pixels.end(),palette.begin()+4*index,palette.begin()+4*index+4);
    upload(appAtlas,GL_RGBA,icons::width,icons::size,pixels.data());
}

void unloadFont() {
    glDeleteTextures(1,&atlas);
    glDeleteTextures(1,&appAtlas);
}

void appIcon(Application app, float x, float top, float z, float side, bool world) {
    const float u = static_cast<float>(static_cast<int>(app)*icons::size)/icons::width;
    const float end = u+static_cast<float>(icons::size)/icons::width;
    const float bottom = top+(world ? -side : side);
    color(white);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,appAtlas);
    glBegin(GL_QUADS);
    glTexCoord2f(u,0); glVertex3f(x,top,z);
    glTexCoord2f(end,0); glVertex3f(x+side,top,z);
    glTexCoord2f(end,1); glVertex3f(x+side,bottom,z);
    glTexCoord2f(u,1); glVertex3f(x,bottom,z);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

void useCanvas(Viewport vp) {
    glViewport(vp.x,vp.y,vp.w,vp.h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0,canvasW,canvasH,0,-1,1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
}

void fill(Rect r, Color c) {
    color(c);
    glRectf(r.x,r.y,r.x+r.w,r.y+r.h);
}

void rounded(Rect r, float radius, Color c) {
    color(c);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(r.x+r.w/2,r.y+r.h/2);
    const Point corners[]{{r.x+r.w-radius,r.y+r.h-radius},{r.x+radius,r.y+r.h-radius},
                          {r.x+radius,r.y+radius},{r.x+r.w-radius,r.y+radius}};
    for (int corner = 0; corner < 4; ++corner) {
        for (int step = 0; step <= 8; ++step) {
            const float a = (corner+step/8.0f)*pi*.5f;
            glVertex2f(corners[corner].x+radius*std::cos(a),corners[corner].y+radius*std::sin(a));
        }
    }
    glVertex2f(r.x+r.w,r.y+r.h-radius);
    glEnd();
}

void panel(Rect r, float radius, Color c) {
    rounded({r.x,r.y+4,r.w,r.h},radius,{.13f,.26f,.24f,.075f});
    rounded(r,radius,line);
    rounded({r.x+1,r.y+1,r.w-2,r.h-2},radius-1,c);
}

void stroke(float x, float y, float x2, float y2, Color c, float thickness) {
    glLineWidth(thickness);
    color(c);
    glBegin(GL_LINES);
    glVertex2f(x,y);
    glVertex2f(x2,y2);
    glEnd();
    glLineWidth(1);
}

void dot(float x, float y, float radius, Color c) {
    color(c);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x,y);
    for (int i = 0; i <= 32; ++i) glVertex2f(x+radius*std::cos(i*pi/16),y+radius*std::sin(i*pi/16));
    glEnd();
}

void ring(float x, float y, float radius, Color c, float thickness) {
    color(c);
    glLineWidth(thickness);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 32; ++i) glVertex2f(x+radius*std::cos(i*pi/16),y+radius*std::sin(i*pi/16));
    glEnd();
    glLineWidth(1);
}

float width(std::string_view value, float size, bool bold) {
    int sum = 0;
    for (unsigned char c : value) {
        const int ix = c >= 32 && c < 127 ? c-32 : '?' - 32;
        sum += font::advance[bold][ix];
    }
    return sum*size/(16*font::em);
}

void textAt(float x,float y,std::string_view value,float size,Color c,bool bold) {
    color(c);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,atlas);
    glBegin(GL_QUADS);
    const float scale = size/font::em;
    const float top = y-font::baseline*scale, bottom = top+font::cellHeight*scale;
    for (unsigned char c : value) {
        const int ix = c >= 32 && c < 127 ? c-32 : '?' - 32;
        const float left = x-2*scale, right = left+font::cellWidth*scale;
        const float u = static_cast<float>(ix%16*font::cellWidth)/font::width;
        const float v = static_cast<float>((ix/16+6*bold)*font::cellHeight)/font::height;
        const float u2 = u+static_cast<float>(font::cellWidth)/font::width;
        const float v2 = v+static_cast<float>(font::cellHeight)/font::height;
        glTexCoord2f(u,v); glVertex2f(left,top);
        glTexCoord2f(u2,v); glVertex2f(right,top);
        glTexCoord2f(u2,v2); glVertex2f(right,bottom);
        glTexCoord2f(u,v2); glVertex2f(left,bottom);
        x += font::advance[bold][ix]*scale/16;
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

void centered(float x,float y,std::string_view label,float size,Color c,bool bold) {
    textAt(x-width(label,size,bold)*.5f,y,label,size,c,bold);
}

void button(Rect r,std::string_view label,bool active,bool enabled) {
    rounded(r,8,active && enabled ? teal : enabled ? line : rgb(0xE2EBE4));
    if (!active && enabled) rounded({r.x+1,r.y+1,r.w-2,r.h-2},7,field);
    centered(r.x+r.w*.5f,r.y+r.h*.5f+5,label,14,active && enabled ? white : enabled ? ink : slate,true);
}

void drawBackdrop(const Demo& demo, Viewport vp) {
    useCanvas(vp);
    fill({0,0,canvasW,canvasH},background);
    fill({0,0,canvasW,108},header);
    for (int i = 0; i < 20; ++i)
        fill({i*72.f,0,72,106},rgb(0x102D33+static_cast<unsigned>(i)*0x000100));
    fill({0,107,canvasW,3},rgb(0x7DB1A1));
    dot(66,54,25,rgb(0xD9EFE0));
    icon(1,66,54,header);
    textAt(106,57,"Rajon Tracker",32,white,true);
    textAt(107,80,"OPENGL CLASSROOM SIMULATION",13,light,true);
    tag(938,44,"SIMULATION",white,rgb(0x2D625D));
    darkButton(normalButton,"Normal",demo.session.mode == Mode::Normal);
    darkButton(examButton,"Exam",demo.session.mode == Mode::Exam);
    darkButton(tourButton,demo.held ? "Resume tour" : demo.guided ? "Pause tour" : "Guided demo",true);
    textAt(43,132,"CLASSROOM SESSION",12,teal,true);
    textAt(986,132,"SESSION MONITOR",12,teal,true);
    leftChrome(demo);
    panelHeader(demo);
}

void drawOverlay(const Demo& demo,const Classroom& room,Viewport vp,float time,bool help,std::string_view notice) {
    useCanvas(vp);
    if (demo.page == Page::Signals) signals(demo,time); else review(demo);
    tag(scene.x+18,scene.y+16,sceneCaption(demo),white,header);
    if (demo.guided) {
        constexpr Rect progress{771,225,162,5};
        rounded({757,214,190,42},7,header);
        fill(progress,rgb(0x375B5F));
        fill({progress.x,progress.y,progress.w*std::clamp(demo.tour/51.f,0.f,1.f),progress.h},rgb(0x9BDBBD));
        textAt(771,246,"GUIDED EXAM",10,white,true);
        const std::string stamp = std::to_string(static_cast<int>(demo.tour))+" / 51 s";
        textAt(933-width(stamp,10),246,stamp,10,light);
    }
    const auto seatBadge = [&](int i) {
        const Point p = room.badges[i];
        const bool highlighted = i == demo.selected;
        if (!scene.contains(p.x-20,p.y-15) || !scene.contains(p.x+20,p.y+12)) return;
        const float r = highlighted ? 13 : 9.5f;
        const Color c = demo.session.elapsed > 0 ? signalColor(demo.session.observation(i).signal) : teal;
        dot(p.x,p.y+1,r+1,line);
        dot(p.x,p.y,r,highlighted ? c : paper);
        if (highlighted) {
            ring(p.x,p.y,r+3,c,1.25f);
            if (demo.session.state == State::Running) {
                const float phase = std::fmod(time*.8f,1.f);
                ring(p.x,p.y,r+4+phase*8,{c.r,c.g,c.b,.65f*(1-phase)});
            }
        }
        centered(p.x,p.y+4,std::to_string(i+1),highlighted ? 12 : 10,highlighted ? white : c,true);
    };
    if (demo.camera != Camera::Faculty) {
        for (int i = 0; i < seats; ++i) if (i != demo.selected) seatBadge(i);
        seatBadge(demo.selected);
    }
    rounded({scene.x+16,scene.y+scene.h-40,239,28},13,paper);
    dot(scene.x+29,scene.y+scene.h-26,3.8f,blue);
    textAt(scene.x+40,scene.y+scene.h-21,"12 seats",12,ink);
    dot(scene.x+105,scene.y+scene.h-26,3.8f,amber);
    textAt(scene.x+116,scene.y+scene.h-21,"Faculty",12,ink);
    dot(scene.x+176,scene.y+scene.h-26,3.8f,green);
    textAt(scene.x+187,scene.y+scene.h-21,"Agent",12,ink);
    pipeline(demo,time);
    textAt(43,891,"H  Controls    /    F  Guided demo    /    Right-drag to orbit    /    Scroll to zoom",11,muted);
    if (demo.pipeline >= 0)
        centered(935,891,pipelineDetails[demo.pipeline],11,teal,true);
    if (!notice.empty()) {
        const float w = std::min(650.f,width(notice,14,true)+30);
        rounded({canvasW-w-46,759,w,34},8,header);
        centered(canvasW-w*.5f-46,781,notice,14,white,true);
    }
    if (help) controls();
}

}
