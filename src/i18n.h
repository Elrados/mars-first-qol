// Texts in the language of the game. English is the key and the fallback.
#pragma once

const char* tr(const char* en);                          // in the current language of the game
const char* trIn(const char* en, const char* code);      // in a given language, e.g. "pt-BR"
void localNumber(char* s);                               // replaces decimal points where a comma is used
