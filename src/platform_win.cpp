// Windows console layer (Console API for input, ANSI/VT sequences for output).
// Needs Windows 10+ (ENABLE_VIRTUAL_TERMINAL_PROCESSING).
#include "platform.h"
#include "keys.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stdlib.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef DISABLE_NEWLINE_AUTO_RETURN
#define DISABLE_NEWLINE_AUTO_RETURN 0x0008
#endif

static HANDLE g_in = INVALID_HANDLE_VALUE;
static HANDLE g_out = INVALID_HANDLE_VALUE;
static DWORD g_in_mode = 0, g_out_mode = 0;
static UINT g_out_cp = 0;
static bool g_raw = false;
static wchar_t g_high = 0;  // pending UTF-16 high surrogate

void term_write(const char* p, size_t n) {
  while (n > 0) {
    DWORD chunk = n > 32768 ? 32768 : (DWORD)n;
    DWORD w = 0;
    if (!WriteFile(g_out, p, chunk, &w, nullptr) || w == 0) return;
    p += w;
    n -= w;
  }
}

void term_leave_raw() {
  if (!g_raw) return;
  static const char seq[] = "\x1b[?25h\x1b[?1049l";
  term_write(seq, sizeof(seq) - 1);
  SetConsoleMode(g_in, g_in_mode);
  SetConsoleMode(g_out, g_out_mode);
  SetConsoleOutputCP(g_out_cp);
  g_raw = false;
}

bool term_enter_raw() {
  g_in = GetStdHandle(STD_INPUT_HANDLE);
  g_out = GetStdHandle(STD_OUTPUT_HANDLE);
  if (!GetConsoleMode(g_in, &g_in_mode) || !GetConsoleMode(g_out, &g_out_mode)) return false;
  g_out_cp = GetConsoleOutputCP();

  DWORD im = g_in_mode;
  im &= ~(DWORD)(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT);
  im |= ENABLE_WINDOW_INPUT;  // deliver resize events
  if (!SetConsoleMode(g_in, im)) return false;

  DWORD om = g_out_mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING |
             DISABLE_NEWLINE_AUTO_RETURN;
  if (!SetConsoleMode(g_out, om)) {
    om &= ~(DWORD)DISABLE_NEWLINE_AUTO_RETURN;
    if (!SetConsoleMode(g_out, om)) {
      SetConsoleMode(g_in, g_in_mode);
      return false;
    }
  }
  SetConsoleOutputCP(CP_UTF8);
  g_raw = true;
  atexit(term_leave_raw);

  static const char seq[] = "\x1b[?1049h\x1b[2J\x1b[H";
  term_write(seq, sizeof(seq) - 1);
  return true;
}

bool term_size(int* rows, int* cols) {
  CONSOLE_SCREEN_BUFFER_INFO csbi;
  if (!GetConsoleScreenBufferInfo(g_out, &csbi)) {
    *rows = 24;
    *cols = 80;
    return false;
  }
  *rows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
  *cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
  return true;
}

int term_read_key() {
  for (;;) {
    INPUT_RECORD rec;
    DWORD n = 0;
    if (!ReadConsoleInputW(g_in, &rec, 1, &n) || n == 0) return KEY_EOF;

    if (rec.EventType == WINDOW_BUFFER_SIZE_EVENT) return KEY_RESIZE;
    if (rec.EventType != KEY_EVENT || !rec.Event.KeyEvent.bKeyDown) continue;

    const KEY_EVENT_RECORD& k = rec.Event.KeyEvent;
    switch (k.wVirtualKeyCode) {
      case VK_UP: return KEY_UP;
      case VK_DOWN: return KEY_DOWN;
      case VK_LEFT: return KEY_LEFT;
      case VK_RIGHT: return KEY_RIGHT;
      case VK_HOME: return KEY_HOME;
      case VK_END: return KEY_END;
      case VK_PRIOR: return KEY_PGUP;
      case VK_NEXT: return KEY_PGDN;
      case VK_DELETE: return KEY_DELETE;
      case VK_BACK: return KEY_BACKSPACE;
      case VK_RETURN: return KEY_ENTER;
      case VK_TAB: return KEY_TAB;
      case VK_ESCAPE: return KEY_ESC;
    }

    // Note: we do NOT filter on Alt: AltGr (needed for @ # { } [ ] on many
    // keyboards, e.g. French AZERTY) is reported as Ctrl+Alt.
    wchar_t w = k.uChar.UnicodeChar;
    if (w == 0) continue;  // modifier-only or unmapped key
    if (w >= 0xD800 && w <= 0xDBFF) {  // high surrogate: wait for the low one
      g_high = w;
      continue;
    }
    if (w >= 0xDC00 && w <= 0xDFFF) {
      if (!g_high) continue;
      int cp = 0x10000 + (((int)g_high - 0xD800) << 10) + ((int)w - 0xDC00);
      g_high = 0;
      return cp;
    }
    return (int)w;
  }
}
