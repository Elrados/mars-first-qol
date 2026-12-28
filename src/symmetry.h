// Geometry of the mirror mode.
//
// A mirrored part would need a mirrored model, which the game does not have. But nearly every part
// is symmetric itself: reflecting it across one of its own planes changes nothing, so this
// reflection combined with the one of the mirror is an ordinary rotation of the same model.
#pragma once
#include <vector>
#include "canvas.h"

// Rotation or reflection with a translation: x -> a * x + b
struct Iso {
    float a[3][3];
    Vec3 b;
    Vec3 turn(Vec3 v) const {
        return {a[0][0] * v.x + a[0][1] * v.y + a[0][2] * v.z, a[1][0] * v.x + a[1][1] * v.y + a[1][2] * v.z, a[2][0] * v.x + a[2][1] * v.y + a[2][2] * v.z};
    }
    Vec3 operator()(Vec3 v) const { return turn(v) + b; }
    bool mirrors() const;       // contains an odd number of reflections
};
Iso operator*(const Iso& p, const Iso& q);
Iso inverse(const Iso& p);
Iso isoOf(Vec3 pos, Quat rot);
bool samePose(const Iso& p, const Iso& q);

struct Point { Vec3 at, normal; bool half; };   // attachment point; half: which end of a moving part

struct PartShape {
    void* so;
    std::vector<Point> points;
    Vec3 centre;                // of the attachment points
    bool movable, servo;
    Vec3 axis;                  // of a servo
    struct Symmetry { Iso m; int cost; };
    std::vector<Symmetry> symmetries;   // best first

    bool fits(const Iso& m) const;      // keeps all attachment points in place
    int pointAt(Vec3 at) const;         // index or -1
    // A servo that has been mirrored this way turns against the mirror image of the original.
    bool reverses(const Iso& m) const;
};

const PartShape* partShape(int partId);     // null = unknown part
bool installSymmetry();
#ifdef DEBUG_SERVER
float shapeChange(const PartShape* s, const Iso& m);   // share of the surface that differs
#endif
