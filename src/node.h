// Per-node settings, stored inline behind the fields of the game's Vehicle.Node objects.
#pragma once
#include "il2cpp.h"
#include "offsets.h"
#include "params.h"

struct Runtime {        // transient driving state, reset whenever the part object changes
    void* part;
    float vel;          // current signed speed of motion parts
    float goal;         // target position of motion parts
    float timer;
    float level;        // ramped output level
    float dir;          // latched direction
    uint8_t hasGoal, on, wasDown, wasDown2, out, phase, returning, started;
};

struct NodeExt {
    int16_t v[kMaxParams];  // value - default, see params.h
    Runtime rt;
};

extern int g_nodeVanillaSize;   // size of a node in the original game

inline NodeExt* ext(void* node) { return (NodeExt*)((char*)node + g_nodeVanillaSize); }

bool nodeInit();                       // must run before the first node is allocated
bool nodeIsTuned(void* node);          // any non-default setting
int nodeGet(void* node, PartKind kind, int id);
void nodeSet(void* node, PartKind kind, int id, int value);
void nodeReset(void* node);
PartKind nodeKind(void* node);
void* nodePartSO(void* node);
PartKind kindOfSO(void* so);

void copySettingsTree(void* from, void* to);
int treeToBytes(void* root, uint8_t* out, int cap);           // 0 = nothing to store
bool treeFromBytes(void* root, const uint8_t* data, int len);
void installSerializationHooks();
