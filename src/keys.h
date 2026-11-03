#pragma once
// A key event is an int:
//   0..0x10FFFF       -> a Unicode code point (Ctrl+letter arrives as 1..26)
//   >= KEY_SPECIAL_BASE -> a special key below
//   KEY_EOF           -> input closed / error
enum : int {
  KEY_EOF = -1,

  KEY_CTRL_O = 15,
  KEY_CTRL_Q = 17,
  KEY_CTRL_S = 19,
  KEY_CTRL_X = 24,
  KEY_TAB = 9,
  KEY_ENTER = 13,
  KEY_ESC = 27,
  KEY_BACKSPACE = 127,

  KEY_SPECIAL_BASE = 0x110000,
  KEY_UP = KEY_SPECIAL_BASE,
  KEY_DOWN,
  KEY_LEFT,
  KEY_RIGHT,
  KEY_HOME,
  KEY_END,
  KEY_PGUP,
  KEY_PGDN,
  KEY_DELETE,
  KEY_RESIZE,
  KEY_NONE   // unrecognised sequence: ignore
};
