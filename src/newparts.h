// Vehicle parts added by the mod: three lamps and a speedometer.
#pragma once
#include "node.h"
#include "part_data.h"
#include "unity.h"

const int kFirstNewId = 240;   // far above the ids of the game
const int kNewPartCount = 4;
const int kHornId = 10;        // saved in place of a new part, so vehicles stay loadable without the mod

inline bool isNewId(int id) { return id >= kFirstNewId && id < kFirstNewId + kNewPartCount; }
inline bool isNewPart(void* node) { return node && isNewId(fld<int>(node, NODE_PART_ID)); }

int newPartIndex(void* so);                     // -1 for parts of the game
PartKind newPartKind(int index);
void makeNewPart(void* node, int index);        // turns the stand-in of a loaded vehicle back into the new part
void newPartsUpdate(void* game);                // once per frame
bool installNewParts();

// --- shared by the parts ------------------------------------------------------------------------------

const int kGlowLayer = 12;     // rendered after the post process that draws the picture of the game
const int kGlowQueue = 2999;
enum { PALETTE_ACCENT = 65, PALETTE_LENS = 130 };

struct Vertex { Vec3 p, n; Vec2 uv; };

inline void* handleTarget(uint32_t h) { return h ? il2cpp_gchandle_get_target(h) : nullptr; }
void keepForever(void* o);
void setItem(void* arr, int i, void* v);
void* newKeepArray(int n);                      // objects stored in it stay alive with the array
void* newMesh(const Vertex* v, int nv, const int* idx, int ni);
// The triangles of one colour, a hair in front of the original ones. accept (optional) gets the centre of a triangle.
void* glowMesh(int part, int piece, int palette, bool (*accept)(Vec3) = nullptr);
void* newMaterial(void* shader);
void* newUnlit();                               // plain colour, not affected by light
void* findShader(const char* name);
void setColor(void* material, const Color& c);
void* newChild(const char* name, void* parentGo, void* mesh, void* material, int layer);
void* childNamed(void* go, const char* name);
void* rendererOf(void* go);

// The game draws moving parts between two physics steps. Objects created by the mod have to be put there each frame.
void* drawnPose(void* go);                      // the component that knows where a part is drawn
void followDrawn(void* go, void* drawnPose);

// Collects the key state of a part. startOn is used when the part has just been created.
Runtime& readKey(void* node, void* part, bool startOn, bool* pressed);

template <typename F> void eachNode(void* node, F&& f) {
    if (!node) return;
    f(node);
    void* ch = fld<void*>(node, NODE_CHILDREN);
    for (int i = 0; i < arrLen(ch); i++) eachNode(arrAt<void*>(ch, i), f);
}

void* tiltHead(void* node, void* go);           // applies the tilt setting; returns the moving piece or null
void* drivenVehicle(void* game);

// f(node, part, head) for the new parts [first, first + count) of the vehicle in use.
template <typename F> void eachDrivenPart(void* game, int first, int count, F&& f) {
    void* vehicle = drivenVehicle(game);
    if (vehicle) eachNode(fld<void*>(vehicle, VEH_ROOT), [&](void* node) {
        int i = fld<int>(node, NODE_PART_ID) - kFirstNewId;
        void* part = i >= first && i < first + count ? fld<void*>(node, NODE_PART) : nullptr;
        void* head = part ? tiltHead(node, fld<void*>(part, PART_GO)) : nullptr;
        if (head) f(node, part, head);
    });
}
