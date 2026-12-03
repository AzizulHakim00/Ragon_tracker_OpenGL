#include "graphics.hpp"

#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>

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
    for (int row = 0; row < latitude; ++row) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int j = 0; j <= longitude; ++j) {
            const float az = 2 * pi * j / longitude;
            for (int side = 0; side <= 1; ++side) {
                const float el = pi * (static_cast<float>(row + side) / latitude - .5f);
                const Vec n{std::cos(el) * std::cos(az), std::sin(el), std::cos(el) * std::sin(az)};
                color(shade(paint, .86f + .13f * scalar(n, {-.35f, .85f, .4f})));
                vertex(center + Vec{size.x * n.x, size.y * n.y, size.z * n.z});
            }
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
    box(0,-.28f,0,14.15f,.28f,11.62f,rgb(0x698783));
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

void monitor(float x, float y, float z, Signal signal, bool lit) {
    box(x,y+.033f,z,.48f,.065f,.34f,legs);
    box(x,y+.19f,z,.086f,.30f,.085f,trim);
    box(x,y+.49f,z,1.14f,.70f,.103f,dark);
    const Color off = rgb(0x335252);
    const Color screen = lit ? (signal == Signal::Idle ? off : rgb(0xB7D9D0)) : off;
    box(x,y+.50f,z+.055f,1.04f,.59f,.011f,screen);
    if (lit && signal != Signal::Idle) {
        box(x,y+.73f,z+.064f,1.03f,.10f,.009f,signalColor(signal));
        box(x-.40f,y+.469f,z+.067f,.17f,.42f,.008f,rgb(0x87AAA6));
        for (int i = 0; i < 4; ++i)
            box(x+.065f-i*.026f,y+.615f-i*.091f,z+.071f,.58f-i*.052f,.031f,.009f,
                i == 1 ? white : rgb(0x5E9389));
    }
    box(x+.45f,y+.171f,z+.065f,.046f,.025f,.013f,lit ? signalColor(signal) : slate);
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

void person(int index, float activity, bool instructor = false) {
    const Color skin[]{rgb(0xBD8565),rgb(0xDFAB85),rgb(0xA77054),rgb(0xE3BA99),rgb(0x98654E)};
    const Color hair[]{rgb(0x362E2B),rgb(0x242E32),rgb(0x4D342A)};
    const Color clothes[]{rgb(0x427F92),rgb(0x647F77),rgb(0xB77553),rgb(0x596B94),
                          rgb(0x3D7570),rgb(0x848451),rgb(0x555773)};
    const Color face = skin[index % 5], scalp = hair[index % 3];
    const Color top = instructor ? rgb(0xCF8C5F) : clothes[index % 7];
    const Color pants = rgb(0x354B55);
    const float hip = instructor ? 1.02f : .63f;
    softShape({0,hip,.04f},{.28f,.21f,.18f},pants);
    for (int s : {-1,1}) {
        const float x = .145f * s;
        const Vec a{x,hip-.03f,0}, knee{x,hip-.10f-(instructor?.35f:0),instructor?-.02f:-.32f};
        limb(a,knee,.111f,pants);
        limb(knee,{x,.12f,knee.z+.025f},.079f,pants);
        softShape({x,.086f,knee.z-.049f},{.106f,.071f,.169f},dark);
    }
    softShape({0,hip+.30f,0},{.319f,.40f,.195f},top);
    softShape({0,hip+.63f,-.035f},{.098f,.16f,.091f},face);
    const float n = activity * .015f;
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
        const Vec elbow{x*1.15f, hip+.24f+(instructor && s==1?.17f:0),-.15f};
        const Vec hand{x*.75f, hip+(instructor && s==1?.63f:.20f)+activity*.025f, instructor?-.24f:-.49f};
        limb(shoulder,elbow,.087f,top);
        limb(elbow,hand,.059f,face);
        softShape(hand,{.070f,.045f,.083f},face);
        if (instructor && s == 1) limb(hand,hand+Vec{.29f,.25f,-.12f},.021f,rgb(0xE6D29E));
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
    monitor(-.12f,.91f,-.26f,obs.signal,powered);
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

void faculty(const Demo& demo, float seconds) {
    ellipse(-4.57f,.013f,-3.93f,1.52f,.98f,{.18f,.23f,.19f,.12f});
    glPushMatrix();
    glTranslatef(-4.59f,0,-4.02f);
    table(2.75f,1.26f,1.07f);
    box(0,.55f,.48f,2.55f,.79f,.11f,rgb(0xB58C61));
    box(0,.57f,.55f,1.63f,.34f,.025f,rgb(0x557E74));
    for (int i = 0; i < 4; ++i) box(-.54f+i*.36f,.57f,.567f,.20f,.038f,.010f,rgb(0xC0D5B8));
    monitor(-.64f,1.07f,-.10f,Signal::Editor,true);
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
    ellipse(3.60f,.014f,-3.87f,.58f,.49f,{.20f,.23f,.15f,.15f});
    glPushMatrix();
    glTranslatef(3.60f,0,-3.91f);
    glRotatef(184+std::sin(seconds*.7f)*5,0,1,0);
    person(13,std::sin(seconds*1.5f),true);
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

void Classroom::update(Camera camera, int selected, float dt) {
    CameraPose target{-.12f,1.36f,.04f,39,34,26.5f};
    if (camera == Camera::Workstation) {
        const Vec desk = deskPosition(selected);
        target = {desk.x-.03f,1.20f,desk.z+.35f,33,24,9.3f};
    } else if (camera == Camera::FloorPlan) {
        target = {0,0,0,0,87,24.5f};
    }
    const float a = 1-std::exp(-5*dt);
    pose.x += (target.x-pose.x)*a;
    pose.y += (target.y-pose.y)*a;
    pose.z += (target.z-pose.z)*a;
    pose.yaw += (target.yaw-pose.yaw)*a;
    pose.pitch += (target.pitch-pose.pitch)*a;
    pose.zoom += (target.zoom-pose.zoom)*a;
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
    glOrtho(-wide,wide,-high,high,-40,40);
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
        badges[i] = {scene.x + scene.w * (.5f + scalar(right,local) / (2*wide)),
                     scene.y + scene.h * (.5f - scalar(up,local) / (2*high))};
    }
    faculty(demo,seconds);
    flow(demo,seconds);
    glDisable(GL_DEPTH_TEST);
}

}
