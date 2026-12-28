#include "i18n.h"
#include <string_view>
#include <unordered_map>
#include "uikit.h"

namespace {

struct Entry { const char *en, *text; };

const Entry kDe[] = {
#include "lang/de.inc"
};
const Entry kFr[] = {
#include "lang/fr.inc"
};
const Entry kEs[] = {
#include "lang/es.inc"
};
const Entry kIt[] = {
#include "lang/it.inc"
};
const Entry kPt[] = {
#include "lang/pt-BR.inc"
};
const Entry kNl[] = {
#include "lang/nl.inc"
};
const Entry kRu[] = {
#include "lang/ru.inc"
};
const Entry kJa[] = {
#include "lang/ja.inc"
};
const Entry kZh[] = {
#include "lang/zh-CN.inc"
};
const Entry kKo[] = {
#include "lang/ko.inc"
};

struct Language {
    char code[3];
    bool comma;
    const Entry* entries;
    size_t count;
    std::unordered_map<std::string_view, const char*> map;
};
#define TABLE(t) t, sizeof t / sizeof *t, {}
Language g_languages[] = {
    {"de", true, TABLE(kDe)}, {"fr", true, TABLE(kFr)}, {"es", true, TABLE(kEs)}, {"it", true, TABLE(kIt)}, {"pt", true, TABLE(kPt)},
    {"nl", true, TABLE(kNl)}, {"ru", true, TABLE(kRu)}, {"ja", false, TABLE(kJa)}, {"zh", false, TABLE(kZh)}, {"ko", false, TABLE(kKo)},
};
#undef TABLE

// Regional variants share one table.
Language* find(const char* code) {
    for (Language& l : g_languages) if (!strncmp(l.code, code, 2)) return &l;
    return nullptr;
}

Language* current() {
    char b[16] = "";
    if (languageCode) unity::utf8(languageCode(nullptr), b, sizeof b);
    return find(b);
}

const char* lookUp(Language* l, const char* en) {
    if (!l) return en;
    if (l->map.empty()) for (size_t i = 0; i < l->count; i++) l->map[l->entries[i].en] = l->entries[i].text;
    auto it = l->map.find(en);
    return it == l->map.end() ? en : it->second;
}

}  // namespace

const char* tr(const char* en) { return lookUp(current(), en); }
const char* trIn(const char* en, const char* code) { return lookUp(find(code), en); }

void localNumber(char* s) {
    Language* l = current();
    if (l && l->comma) for (; *s; s++) if (*s == '.') *s = ',';
}
