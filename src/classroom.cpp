#include "graphics.hpp"

#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace ragon {
namespace {

constexpr float pi = 3.14159265358979323846f;
constexpr Color wall = rgb(0xDCECE8), wood = rgb(0xD8A46D), legs = rgb(0x587875);
constexpr Color dark = rgb(0x203537), trim = rgb(0x5E8681);

struct Vec { float x, y, z; };
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float scalar(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
void vertex(Vec p) { glVertex3f(p.x, p.y, p.z); }
void color(Color c) { glColor4f(c.r, c.g, c.b, c.a); }
Color shade(Color c, float f) { return {c.r * f, c.g * f, c.b * f, c.a}; }
float rad(float deg) { return deg * pi / 180; }

Vec deskPosition(int seat) { return {-4.8f + 3.2f * (seat % 4), 0, -1.48f + 2.62f * (seat / 4)}; }

void quad(Vec a, Vec b, Vec c, Vec d, Color paint) {
    color(paint);
    glBegin(GL_QUADS);
    vertex(a); vertex(b); vertex(c); vertex(d);
    glEnd();
}

void box(float x, float y, float z, float w, float h, float d, Color paint) {
    const Vec v[8]{
        {x-w/2,y-h/2,z-d/2}, {x+w/2,y-h/2,z-d/2}, {x+w/2,y-h/2,z+d/2}, {x-w/2,y-h/2,z+d/2},
        {x-w/2,y+h/2,z-d/2}, {x+w/2,y+h/2,z-d/2}, {x+w/2,y+h/2,z+d/2}, {x-w/2,y+h/2,z+d/2}
    };
    quad(v[4], v[5], v[6], v[7], paint);
    quad(v[0], v[1], v[5], v[4], shade(paint, .83f));
    quad(v[3], v[2], v[6], v[7], shade(paint, .90f));
    quad(v[0], v[3], v[7], v[4], shade(paint, .93f));
    quad(v[1], v[2], v[6], v[5], shade(paint, .76f));
    quad(v[0], v[1], v[2], v[3], shade(paint, .72f));
}

void softShape(Vec center, Vec size, Color paint) {
    constexpr int latitude = 8, longitude = 14;
    using Strip = std::array<Vec,(longitude+1)*2>;
    static const auto strips = [] {
        std::array<Strip,latitude> mesh{};
        for (int row = 0; row < latitude; ++row) {
            for (int j = 0; j <= longitude; ++j) {
                const float az = 2*pi*j/longitude;
                for (int side = 0; side <= 1; ++side) {
                    const float el = pi*(static_cast<float>(row+side)/latitude-.5f);
                    mesh[row][2*j+side] = {std::cos(el)*std::cos(az),std::sin(el),std::cos(el)*std::sin(az)};
                }
            }
        }
        return mesh;
    }();
    for (const auto& strip : strips) {
        glBegin(GL_TRIANGLE_STRIP);
        for (Vec n : strip) {
            color(shade(paint,.87f+.13f*scalar(n,{-.35f,.85f,.4f})));
            vertex(center+Vec{size.x*n.x,size.y*n.y,size.z*n.z});
        }
        glEnd();
    }
}

void limb(Vec a, Vec b, float radius, Color c) {
    const Vec d = b - a;
    const float length = std::sqrt(scalar(d, d));
    glPushMatrix();
    glTranslatef(a.x, a.y, a.z);
    glRotatef(std::atan2(d.x, d.z) * 180 / pi, 0, 1, 0);
    glRotatef(std::acos(std::clamp(d.y / length, -1.0f, 1.0f)) * 180 / pi, 1, 0, 0);
    softShape({0, length * .5f, 0}, {radius, length * .63f, radius}, c);
    glPopMatrix();
}

void ellipse(float x, float y, float z, float rx, float rz, Color c, float inner = 0) {
    color(c);
    if (inner == 0) {
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(x, y, z);
    } else {
        glBegin(GL_TRIANGLE_STRIP);
    }
    for (int i = 0; i <= 40; ++i) {
        const float a = i * 2 * pi / 40;
        const float dx = std::cos(a) * rx, dz = std::sin(a) * rz;
        glVertex3f(x + dx, y, z + dz);
        if (inner > 0) glVertex3f(x + dx * inner, y, z + dz * inner);
    }
    glEnd();
}

void plant(float x, float z) {
    const Color foliage[]{rgb(0x528969), rgb(0x82A86D), rgb(0x386E57)};
    box(x,.22f,z,.55f,.43f,.54f,rgb(0xBF886E));
    box(x,.43f,z,.61f,.10f,.59f,rgb(0xD39D83));
    for (int i = 0; i < 7; ++i) {
        const float az = i * 2.40f;
        const Vec root{x, .37f, z};
        const Vec end{x+.36f*std::cos(az), .91f+.11f*(i%3), z+.36f*std::sin(az)};
        limb(root,end,.022f,foliage[2]);
        softShape(end,{.23f,.20f,.17f},foliage[i%3]);
    }
}

void roomShell(Mode mode) {
    ellipse(.36f,-.44f,.30f,8.7f,7.15f,{.13f,.26f,.27f,.07f});
    ellipse(.23f,-.43f,.30f,8.1f,6.47f,{.13f,.26f,.27f,.11f});
    box(0,-.33f,0,14.26f,.19f,11.73f,rgb(0x476866));
    box(0,-.245f,0,14.19f,.07f,11.66f,rgb(0xA5AD96));
    box(0,-.115f,0,14.06f,.22f,11.54f,rgb(0xB58C66));
    // Alternating staggered oak boards.
    const Color floor[] = {rgb(0xE9C79D), rgb(0xDFBA90), rgb(0xEBCDA7), rgb(0xE3BF97), rgb(0xE6C49D)};
    for (int i = 0; i < 24; ++i) {
        const float z = -5.74f + .478f * i;
        float start = -7.00f;
        for (int j = 0; start < 6.99f; ++j) {
            const float end = std::min(7.00f, start + (j == 0 ? 1.20f + .63f * (i % 4) : 3.40f));
            quad({start,.002f,z},{end-.015f,.002f,z},{end-.015f,.002f,z+.463f},
                 {start,.002f,z+.463f},floor[(i*3+j*2)%5]);
            start = end;
        }
    }
    // Window reflections land on the oak boards before the desks are drawn.
    for (int i = 0; i < 5; ++i) {
        const float z = -4.85f+1.96f*i;
        quad({-6.79f,.006f,z},{-3.17f,.006f,z+.82f},{-3.17f,.006f,z+1.94f},
             {-6.79f,.006f,z+1.21f},{1.f,.95f,.70f,.25f});
        quad({-6.79f,.007f,z+.57f},{-3.17f,.007f,z+1.35f},{-3.17f,.007f,z+1.43f},
             {-6.79f,.007f,z+.66f},{.34f,.48f,.47f,.12f});
    }
    box(0,2.12f,-5.62f,14.07f,4.24f,.23f,wall);
    box(0,.10f,-5.46f,13.90f,.20f,.13f,trim);
    box(-6.97f,2.12f,0,.23f,4.24f,11.50f,wall);
    box(-6.81f,.10f,0,.12f,.20f,11.35f,trim);

    // Five window bays with mullions and pale outdoor reflections.
    for (int i = 0; i < 5; ++i) {
        const float z = -4.17f + 1.96f * i;
        box(-6.82f,2.63f,z,.10f,1.94f,1.92f,rgb(0x698E8B));
        box(-6.75f,2.63f,z,.03f,1.78f,1.76f,rgb(0xB4DCDF));
        quad({-6.726f,2.16f,z-.86f},{-6.726f,2.63f,z+.86f},
             {-6.726f,3.29f,z+.86f},{-6.726f,2.82f,z-.86f},rgb(0xCFEBE9));
        box(-6.71f,2.57f,z,.04f,.045f,1.84f,rgb(0x79A1A0));
        box(-6.66f,1.68f,z,.30f,.08f,1.94f,rgb(0xF0F5EC));
    }
    // Front board, chalk rail, and simple whiteboard sketch.
    box(.38f,2.63f,-5.45f,8.45f,2.33f,.12f,rgb(0x406765));
    box(.38f,2.64f,-5.365f,8.24f,2.11f,.055f,rgb(0x246A67));
    box(.38f,1.50f,-5.29f,8.25f,.075f,.27f,rgb(0x77968C));
    const Color chalk = rgb(0xC3E2CB);
    box(-2.13f,3.24f,-5.331f,2.05f,.067f,.004f,chalk);
    box(-2.48f,2.87f,-5.331f,1.35f,.044f,.004f,chalk);
    box(-2.28f,2.58f,-5.331f,1.75f,.044f,.004f,chalk);
    box(-2.63f,2.30f,-5.331f,1.05f,.044f,.004f,chalk);
    for (int i = 0; i < 4; ++i) {
        const float x = -.16f + i * 1.19f;
        box(x,2.66f,-5.330f,.58f,.40f,.005f,
            i == 0 && mode == Mode::Exam ? rgb(0xDC9D67) : rgb(0x80ABA0));
        if (i < 3) box(x+.59f,2.66f,-5.327f,.55f,.033f,.004f,chalk);
    }
    box(1.58f,1.57f,-5.24f,.26f,.05f,.09f,rgb(0xE4D5A0));

    box(5.35f,2.68f,-5.45f,1.08f,1.56f,.10f,rgb(0x95AAA2));
    box(5.35f,2.68f,-5.386f,.96f,1.43f,.02f,rgb(0xF8F1DC));
    box(5.35f,3.10f,-5.367f,.67f,.13f,.013f,rgb(0xDCAD76));
    for (int j = 0; j < 4; ++j) {
        box(5.10f,2.83f-j*.18f,-5.369f,.13f,.07f,.014f,trim);
        box(5.45f,2.83f-j*.18f,-5.369f,.39f,.044f,.014f,trim);
    }
    softShape({-5.48f,3.38f,-5.415f},{.35f,.35f,.060f},trim);
    softShape({-5.48f,3.38f,-5.364f},{.285f,.285f,.041f},rgb(0xF5EAD6));
    box(-5.48f,3.455f,-5.315f,.026f,.15f,.025f,dark);
    box(-5.40f,3.38f,-5.315f,.17f,.026f,.025f,dark);
    plant(6.13f,-4.55f);
    plant(-6.21f,4.74f);
}

void table(float wide, float depth, float height) {
    box(0,height-.055f,0,wide,.11f,depth,wood);
    box(0,height-.17f,0,wide-.24f,.15f,depth-.26f,rgb(0xAD825B));
    for (float x : {-1.0f, 1.0f}) {
        for (float z : {-1.0f, 1.0f}) {
            box(x*(wide*.5f-.15f),height*.46f,z*(depth*.5f-.16f),.09f,height*.92f,.09f,legs);
        }
    }
}

void monitor(float x, float y, float z, Signal signal, Application app, bool lit,
             float seconds, float activity = 0, bool facultyScreen = false) {
    box(x,y+.033f,z,.48f,.065f,.34f,legs);
    box(x,y+.19f,z,.086f,.30f,.085f,trim);
    box(x,y+.49f,z,1.14f,.70f,.103f,dark);
    const bool idle = signal == Signal::Idle;
    const Color shell = !lit || idle ? rgb(0x243F45) :
                        signal == Signal::Editor && !facultyScreen ? rgb(0x1C3A44) : rgb(0xECF2EE);
    const Color accent = lit && !idle ? signalColor(signal) : slate;
    const auto pixel = [&](float sx,float sy,float w,float h,Color c) {
        box(x+sx,y+.50f+sy,z+.070f,w,h,.005f,c);
    };
    box(x,y+.50f,z+.055f,1.04f,.59f,.011f,shell);
    if (lit && !idle) {
        pixel(0,.236f,1.025f,.076f,accent);
        if (!facultyScreen) {
            pixel(-.421f,.230f,.145f,.129f,rgb(0xF3F7F3));
            appIcon(app,x-.473f,y+.782f,z+.077f,.104f,true);
        }
        for (int i = 0; i < 3; ++i)
            pixel(.34f+.05f*i,.236f,.019f,.019f,rgb(0xDDEBE2));
        if (facultyScreen) {
            for (int i = 0; i < 8; ++i) {
                const float scale = .23f+.68f*std::abs(std::sin(i*1.45f+seconds*.9f));
                const float h = .22f*scale;
                pixel(-.43f+.115f*i,-.185f+h*.5f,.071f,h,
                      i < 6 ? rgb(0x338678) : rgb(0xC68653));
            }
            pixel(-.21f,.12f,.48f,.035f,rgb(0x769694));
        } else if (signal == Signal::Editor) {
            pixel(-.42f,-.016f,.16f,.39f,rgb(0x31535E));
            for (int i = 0; i < 5; ++i) {
                const float lead = static_cast<float>(i%3)*.048f;
                pixel(-.08f+lead,.135f-i*.072f,.31f+lead,.027f,
                      i%2 ? rgb(0x91C7AB) : rgb(0xC6DFE0));
            }
            if (std::fmod(seconds+activity,1.05f)<.61f)
                pixel(.16f,-.154f,.014f,.047f,rgb(0xD9F8E0));
        } else {
            pixel(0,.148f,.84f,.044f,rgb(0xBBCFDA));
            const bool chat = signal == Signal::AiTitle;
            if (chat) {
                pixel(-.326f,-.03f,.24f,.26f,rgb(0xFFFFFF));
                appIcon(Application::ChatGPT,x-.426f,y+.569f,z+.077f,.20f,true);
            }
            const int shift = static_cast<int>(seconds*.48f+activity)%3;
            for (int i = 0; i < 4; ++i) {
                const float length = (chat ? .48f : .69f)-.08f*((i+shift)%3);
                pixel((chat ? -.15f : -.39f)+length*.5f,.056f-i*.069f,length,.030f,
                      chat && i == 0 ? rgb(0xD0A179) : rgb(0x81A6AA));
            }
        }
    } else if (idle && lit) {
        pixel(0,-.010f,.23f,.023f,rgb(0x698989));
    }
    box(x+.445f,y+.169f,z+.065f,.045f,.021f,.013f,accent);
}

void chair() {
    const auto frame = rgb(0x547B78), upholstery = rgb(0x3C7470);
    box(0,.44f,0,.63f,.13f,.62f,upholstery);
    box(0,.83f,.31f,.64f,.60f,.11f,upholstery);
    for (float x : {-.25f,.25f}) {
        box(x,.23f,-.24f,.068f,.43f,.068f,frame);
        box(x,.41f,.25f,.068f,.82f,.068f,frame);
    }
}

void person(int index, float activity, bool instructor = false, float pace = 0, float gait = 0, float gesture = 0) {
    const Color skin[]{rgb(0xBD8565),rgb(0xDFAB85),rgb(0xA77054),rgb(0xE3BA99),rgb(0x98654E)};
    const Color hair[]{rgb(0x362E2B),rgb(0x242E32),rgb(0x4D342A)};
    const Color clothes[]{rgb(0x427F92),rgb(0x647F77),rgb(0xB77553),rgb(0x596B94),
                          rgb(0x3D7570),rgb(0x848451),rgb(0x555773)};
    const Color face = skin[index % 5], scalp = hair[index % 3];
    const Color top = instructor ? rgb(0xB86142) : clothes[index % 7];
    const Color pants = rgb(0x354B55);
    const float hip = instructor ? 1.02f+.036f*pace*std::cos(2*gait) : .63f;
    softShape({0,hip,.04f},{.28f,.21f,.18f},pants);
    for (int s : {-1,1}) {
        const float x = .145f * s;
        const float swing = s*std::sin(gait)*pace;
        const float lift = std::max(0.f,s*std::cos(gait))*pace*.13f;
        const Vec a{x,hip-.03f,0};
        const Vec knee{x,hip-(instructor?.45f:.10f),instructor ? -.055f+swing*.19f : -.32f};
        const float foot = instructor ? swing*.33f : knee.z+.025f;
        limb(a,knee,.111f,pants);
        limb(knee,{x,.12f+lift,foot},.079f,pants);
        softShape({x,.086f+lift,foot-.074f},{.106f,.071f,.169f},dark);
    }
    softShape({0,hip+.30f,0},{.319f,.40f,.195f},top);
    softShape({0,hip+.63f,-.035f},{.098f,.16f,.091f},face);
    if (instructor) {
        const auto shirt = rgb(0xF0DDD2);
        limb({-.12f,hip+.60f,-.11f},{0,hip+.39f,-.20f},.045f,shirt);
        limb({.12f,hip+.60f,-.11f},{0,hip+.39f,-.20f},.045f,shirt);
    }
    const float n = activity * (instructor ? .027f : .018f);
    softShape({n,hip+.85f,-.065f},{.187f,.229f,.174f},face);
    softShape({n,hip+.947f,-.040f},{.192f,.155f,.175f},scalp);
    softShape({n,hip+.865f,.039f},{.181f,.207f,.113f},scalp);
    for (int s : {-1,1}) {
        softShape({n+s*.171f,hip+.835f,-.075f},{.038f,.062f,.045f},face);
        softShape({n+s*.069f,hip+.864f,-.223f},{.017f,.021f,.011f},dark);
    }
    for (int s : {-1,1}) {
        const float x = s * .28f;
        const Vec shoulder{x,hip+.46f,0};
        const float raise = instructor ? gesture*(s > 0 ? 1.f : .36f) : 0;
        const float swing = instructor ? -s*std::sin(gait)*pace : 0;
        const Vec elbow{x*1.15f+s*.08f*raise,hip+.24f+.19f*raise,-.10f+.12f*swing};
        const Vec hand{x*.75f+s*.45f*raise,
                       hip+(instructor ? .02f+.68f*raise : .20f)+activity*.036f*s,
                       instructor ? -.055f-.33f*raise+.24f*swing : -.49f+activity*.026f*s};
        limb(shoulder,elbow,.087f,top);
        limb(elbow,hand,.059f,face);
        softShape(hand,{.070f,.045f,.083f},face);
        if (instructor && s == 1)
            limb(hand,hand+Vec{.10f+raise*.20f,.08f+raise*.17f,-.06f},.017f,rgb(0xE6D29E));
    }
}

void workstation(const Demo& demo, int index, float seconds) {
    const auto obs = demo.session.observation(index);
    const bool powered = demo.session.state != State::Ready;
    const bool selected = demo.selected == index;
    const Color c = powered ? signalColor(obs.signal) : teal;
    const Vec p = deskPosition(index);
    ellipse(p.x+.15f,.011f,p.z+.30f,1.25f,1.00f,{.20f,.23f,.15f,.11f});
    ellipse(p.x+.14f,.013f,p.z+.26f,.95f,.81f,{.20f,.23f,.15f,.09f});
    if (selected) {
        ellipse(p.x,.021f,p.z+.27f,1.26f,1.05f,{c.r,c.g,c.b,.23f});
        ellipse(p.x,.025f,p.z+.27f,1.29f,1.08f,c,.972f);
    }
    glPushMatrix();
    glTranslatef(p.x,0,p.z);
    table(2.16f,1.03f,.91f);
    const float screenTime = demo.session.state == State::Running ? seconds : static_cast<float>(demo.session.elapsed);
    monitor(-.12f,.91f,-.26f,obs.signal,obs.app,powered,screenTime,static_cast<float>(index));
    box(-.14f,.927f,.20f,.68f,.031f,.24f,rgb(0x375B59));
    for (int i = 0; i < 7; ++i) box(-.40f+.086f*i,.947f,.20f,.058f,.011f,.16f,rgb(0x73928C));
    softShape({.40f,.944f,.23f},{.073f,.035f,.101f},dark);
    box(.75f,.939f,-.10f,.31f,.047f,.36f,index%3 == 0 ? rgb(0xA45D4A) : rgb(0x6C9B88));
    box(.75f,.965f,-.10f,.26f,.010f,.29f,rgb(0xF5E7C8));
    glTranslatef(0,0,.87f);
    chair();
    float typing = 0;
    if (demo.session.state == State::Running && obs.signal != Signal::Idle)
        typing = std::sin(seconds * 7.5f + index * .65f);
    person(index, typing);
    glPopMatrix();
}

struct TeacherPose {
    Vec location;
    float yaw, pace, gait, gesture;
};

float smooth(float x) {
    x = std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}

float turn(float from, float to, float amount) {
    return from + std::remainder(to-from,360.f)*amount;
}

TeacherPose teacherAt(float seconds) {
    struct Stop { Vec point; float face, holdUntil, walkUntil; };
    static constexpr Stop stops[]{
        {{3.55f,0,-3.87f},165,1.1f,4.6f},
        {{.52f,0,-3.18f},177,6.1f,9.2f},
        {{-2.35f,0,-3.06f},190,11.3f,14.8f},
        {{.58f,0,-3.20f},155,15.6f,19.0f}
    };
    const float t = std::fmod(seconds,19.f);
    for (std::size_t i = 0; i < std::size(stops); ++i) {
        const auto& at = stops[i];
        if (t >= at.walkUntil) continue;
        const auto& next = stops[(i+1)%std::size(stops)];
        const float u = std::clamp((t-at.holdUntil)/(at.walkUntil-at.holdUntil),0.f,1.f);
        const float travel = smooth(u);
        const auto delta = next.point-at.point;
        const float direction = std::atan2(-delta.x,-delta.z)*180/pi;
        const float yaw = u < .5f ? turn(at.face,direction,smooth(u/.24f)) :
                                    turn(direction,next.face,smooth((u-.76f)/.24f));
        const float stride = std::sin(pi*u);
        const float gait = travel * std::hypot(delta.x,delta.z) * 2*pi/.76f;
        const float arm = (.56f+.38f*std::sin(seconds*2.5f))*(1-smooth(stride*1.65f));
        return {at.point+delta*travel,yaw,stride,gait,arm};
    }
    return {stops[0].point,stops[0].face,0,0,0};
}

void faculty(const Demo& demo, float seconds) {
    ellipse(-4.57f,.013f,-3.93f,1.52f,.98f,{.18f,.23f,.19f,.12f});
    glPushMatrix();
    glTranslatef(-4.59f,0,-4.02f);
    table(2.75f,1.26f,1.07f);
    box(0,.55f,.48f,2.55f,.79f,.11f,rgb(0xB58C61));
    box(0,.57f,.55f,1.63f,.34f,.025f,rgb(0x557E74));
    for (int i = 0; i < 4; ++i) box(-.54f+i*.36f,.57f,.567f,.20f,.038f,.010f,rgb(0xC0D5B8));
    monitor(-.64f,1.07f,-.10f,Signal::Editor,Application::VSCode,true,seconds,0,true);
    box(.54f,1.097f,.08f,.53f,.06f,.40f,rgb(0xF1E5C8));
    box(.65f,1.143f,.11f,.39f,.035f,.28f,rgb(0x8DAB98));
    box(.72f,1.16f,-.35f,.49f,.17f,.36f,rgb(0x2D5C55));
    const bool running = demo.session.state == State::Running;
    const Color led = running ? rgb(0xA6E4A1) : slate;
    softShape({.72f,1.249f,-.35f},{.075f,.018f,.075f},led);
    if (running) {
        const float phase = std::fmod(seconds*.80f,1.0f);
        const float r = .11f+.24f*phase;
        ellipse(.72f,1.26f,-.35f,r,r,{led.r,led.g,led.b,.80f*(1-phase)},.83f);
    }
    glPopMatrix();
    const auto teacher = teacherAt(seconds);
    ellipse(teacher.location.x+.19f,.015f,teacher.location.z+.12f,.64f,.43f,{.18f,.17f,.15f,.13f});
    ellipse(teacher.location.x,.017f,teacher.location.z,.35f,.29f,{.18f,.17f,.15f,.14f});
    glPushMatrix();
    glTranslatef(teacher.location.x,0,teacher.location.z);
    glRotatef(teacher.yaw,0,1,0);
    person(13,std::sin(seconds*1.9f),true,teacher.pace,teacher.gait,teacher.gesture);
    glPopMatrix();
}

void flow(const Demo& demo, float seconds) {
    if (demo.session.state != State::Running) return;
    const Vec desk = deskPosition(demo.selected);
    const Vec start{desk.x-.11f,1.81f,desk.z-.23f}, end{-3.87f,1.27f,-4.37f};
    const auto path = [&](float u) {
        return start * (1-u) + end * u + Vec{0, std::sin(u * pi) * 1.32f, 0};
    };
    const Color trail = signalColor(demo.session.observation(demo.selected).signal);
    glLineWidth(1.4f);
    glBegin(GL_LINE_STRIP);
    color({trail.r,trail.g,trail.b,.38f});
    for (int i = 0; i <= 28; ++i) vertex(path(i / 28.0f));
    glEnd();
    glLineWidth(1);
    for (int i = 0; i < 3; ++i) {
        const float u = std::fmod(seconds*.65f+i*.30f,1.0f);
        softShape(path(u),{.068f,.068f,.068f},trail);
    }
}

}

void Classroom::orbit(float dx, float dy) {
    orbitYaw = std::clamp(orbitYaw+dx*.21f,-29.f,31.f);
    orbitPitch = std::clamp(orbitPitch+dy*.18f,-15.f,15.f);
}

void Classroom::zoom(float steps) {
    zoomOffset = std::clamp(zoomOffset+steps,-4.f,5.f);
}

void Classroom::update(const Demo& demo, float dt) {
    const auto camera = demo.camera;
    const int selected = demo.selected;
    if (camera != previous || (camera == Camera::Workstation && selected != previousSeat)) {
        from = pose;
        transition = 0;
        if (camera != previous) orbitYaw = orbitPitch = zoomOffset = 0;
        previous = camera;
        previousSeat = selected;
    }
    CameraPose target{-.12f,1.52f,.04f,39,36,26.f,.018f};
    if (camera == Camera::Workstation) {
        const auto desk = deskPosition(selected);
        target = {desk.x-.03f,1.15f,desk.z+.30f,34,23,7.25f,.029f};
    } else if (camera == Camera::FloorPlan) {
        target = {0,0,0,0,88,24.5f,0};
    } else if (camera == Camera::Faculty) {
        target = {.38f,1.24f,-3.38f,42,22,10.2f,.020f};
    }
    if (camera != Camera::FloorPlan) {
        target.yaw += orbitYaw;
        target.pitch = std::clamp(target.pitch+orbitPitch,10.f,78.f);
    }
    target.zoom = std::max(4.6f,target.zoom-zoomOffset);
    transition = std::min(1.f,transition+dt/(demo.guided ? 1.72f : 1.18f));
    if (transition >= 1.f) {
        pose = target;
        return;
    }
    const float w = smooth(transition);
    const auto mix = [w](float a,float b) { return a+(b-a)*w; };
    pose = {mix(from.x,target.x),mix(from.y,target.y),mix(from.z,target.z),
            turn(from.yaw,target.yaw,w),mix(from.pitch,target.pitch),
            mix(from.zoom,target.zoom),mix(from.perspective,target.perspective)};
}

void Classroom::draw(const Demo& demo, Viewport vp, float seconds) {
    const int x = vp.x + static_cast<int>(scene.x * vp.w / canvasW);
    const int y = vp.y + static_cast<int>((canvasH-scene.y-scene.h) * vp.h / canvasH);
    const int w = static_cast<int>(scene.w * vp.w / canvasW), h = static_cast<int>(scene.h * vp.h / canvasH);
    glViewport(x,y,w,h);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    const float wide = pose.zoom * .5f, high = wide * scene.h / scene.w;
    // The perspective term eases to zero for a true overhead floor plan.
    const GLfloat projection[]{
        1/wide,0,0,0, 0,1/high,0,0, 0,0,-1.f/40,-pose.perspective, 0,0,0,1
    };
    glLoadMatrixf(projection);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    const float cs = std::cos(rad(pose.yaw)), sn = std::sin(rad(pose.yaw));
    const float elev = std::sin(rad(pose.pitch)), flat = std::cos(rad(pose.pitch));
    const Vec right{cs,0,-sn}, up{-sn*elev,flat,-cs*elev}, eye{sn*flat,elev,cs*flat};
    const GLfloat frame[]{
        right.x,up.x,eye.x,0,right.y,up.y,eye.y,0,right.z,up.z,eye.z,0,0,0,0,1
    };
    glMultMatrixf(frame);
    glTranslatef(-pose.x,-pose.y,-pose.z);

    roomShell(demo.session.mode);
    for (int i = 0; i < seats; ++i) {
        workstation(demo,i,seconds);
        const Vec world = deskPosition(i) + Vec{-.12f,1.98f,-.26f};
        const Vec local = world - Vec{pose.x,pose.y,pose.z};
        const float depth = 1-pose.perspective*scalar(eye,local);
        badges[i] = {scene.x + scene.w * (.5f + scalar(right,local) / (2*wide*depth)),
                     scene.y + scene.h * (.5f - scalar(up,local) / (2*high*depth))};
    }
    faculty(demo,seconds);
    flow(demo,seconds);
    glDisable(GL_DEPTH_TEST);
}

}
