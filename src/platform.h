#pragma once
#include <stddef.h>

// The ONLY header the rest of the editor uses to talk to the OS.
// Implemented in platform_posix.cpp and platform_win.cpp.

bool term_enter_raw();                 // raw mode + alternate screen. false on failure
void term_leave_raw();                 // restore terminal (idempotent, also runs at exit)
bool term_size(int* rows, int* cols);  // current terminal size
int  term_read_key();                  // blocks; returns a key event (see keys.h)
void term_write(const char* p, size_t n);  // write UTF-8 / ANSI bytes to the terminal
