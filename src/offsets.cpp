#include "offsets.h"
#include "il2cpp.h"

#define X(id, cls, field) int id = 0;
GAME_FIELDS(X)
#undef X
int PLAYER_NO_PART_COST, PLAYER_ALL_UNLOCKED, POINT_SIZE, POINT_HALF;

const int kHeader = 0x10;   // field positions of value types include an object header

static int position(const char* cls, const char* field) {
    Il2CppClass* k = findClass("", cls);
    FieldInfo* f = k ? il2cpp_class_get_field_from_name(k, field) : nullptr;
    if (f) return (int)il2cpp_field_get_offset(f);
    LOG("missing field: %s.%s", cls, field);
    g_missing++;
    return 0;
}

void bindOffsets() {
#define X(id, cls, field) id = position(cls, field);
    GAME_FIELDS(X)
#undef X
    PLAYER_NO_PART_COST = PLAYER_SETTINGS + position("PlaySettings", "noPartCost") - kHeader;
    PLAYER_ALL_UNLOCKED = PLAYER_SETTINGS + position("PlaySettings", "allPartsUnlocked") - kHeader;
    POINT_HALF = position("PartSO.AttachmentPoint", "fixedToParent") - kHeader;
    if (Il2CppClass* point = findClass("", "PartSO.AttachmentPoint")) POINT_SIZE = il2cpp_class_instance_size(point) - kHeader;
}
