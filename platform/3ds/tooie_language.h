// Rare's French, German and Spanish, from the player's European ROM
// (tooie_language.cpp).
#ifndef TOOIE_LANGUAGE_H
#define TOOIE_LANGUAGE_H

namespace tooie_language {

// Looks for a European (PAL) Banjo-Tooie in the folder (any file name, .z64,
// .v64 or .n64) and reads its asset table. True when one was found.
bool init(const char* folder);
bool available();
// Reads the text of every language into memory (704 KB), once, so that the
// game doesn't wait on the SD card for each line.
void hold_text();

}   // namespace tooie_language

#endif
