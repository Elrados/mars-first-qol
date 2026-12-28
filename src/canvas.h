// Vector helpers and a flat drawing surface on the UI layer, used by the balance overlay and the
// mirror planes. Units are those of the UI camera: the screen is 10 high, its centre is 0, 0.
#pragma once
#include "uikit.h"

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(Vec3 a) { return sqrtf(dot(a, a)); }
inline Vec3 rotate(Quat q, Vec3 v) {
    Vec3 u = {q.x, q.y, q.z}, t = cross(u, v) * 2;
    return v + t * q.w + cross(u, t);
}
inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, float k) { return {a.x * k, a.y * k}; }
inline float len(Vec2 a) { return sqrtf(a.x * a.x + a.y * a.y); }

const float kPi = 3.14159265f;
const Color kDark = {0.13f, 0.10f, 0.17f, 1}, kWhite = {1, 1, 1, 1}, kCream = {1.00f, 0.97f, 0.90f, 1};
inline Color fade(Color k, float a) { k.a *= a; return k; }

// One mesh, rebuilt every frame. Later shapes cover earlier ones.
struct Canvas {
    void *go = nullptr, *mesh, *text, *label, *positions, *colors, *indices;
    int n = 0, capacity = 0;
    float pixel = 0.01f;
    char shown[512];
    Handles keep;

    bool create(void* uiRoot, const char* name, int vertices);  // with one text, left aligned
    void begin(float screenHeight) { n = 0; pixel = 10 / screenHeight; }
    void upload();
    void show();
    void hide();
    void write(const char* s);      // changes the text
    Vec2 textSize();

    void vertex(Vec2 p, Color k);
    void triangle(Vec2 a, Color ka, Vec2 b, Color kb, Vec2 d, Color kd);
    void quad(Vec2 a, Vec2 b, Color k1, Vec2 d, Vec2 e, Color k2);  // edge a-b in k1, edge d-e in k2
    void line(Vec2 a, Vec2 b, float width, Color k);
    void sector(Vec2 at, float r, float from, float to, Color k);
    void disc(Vec2 at, float r, Color k) { sector(at, r, 0, 2 * kPi, k); }
    void box(Vec2 topLeft, Vec2 size, float grow, Color k);
};

struct View {
    void* camera;
    Vec3 pos; Quat rot;     // pose of the root part on screen
    void* scaled;           // the editor scales the vehicle instead of moving its camera
    float width, height;
    void setCamera(void* c) { camera = c; width = (float)unity::cam_width(c); height = (float)unity::cam_height(c); }
    bool project(Vec3 local, Vec2* out) const;
};

void* confObject();         // the game's global configuration, null while there is none
bool installCanvas();
