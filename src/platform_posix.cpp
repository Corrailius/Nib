// Linux / macOS terminal layer (termios + ANSI escapes).
#include "platform.h"
#include "keys.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

static termios g_orig;
static bool g_raw = false;
static volatile sig_atomic_t g_resized = 0;

// Small input buffer: one read() syscall can serve many keystrokes (pasting).
static unsigned char g_ibuf[256];
static size_t g_ipos = 0, g_ilen = 0;

void term_write(const char* p, size_t n) {
  while (n > 0) {
    ssize_t w = write(STDOUT_FILENO, p, n);
    if (w < 0) {
      if (errno == EINTR) continue;
      return;
    }
    p += w;
    n -= (size_t)w;
  }
}

void term_leave_raw() {
  if (!g_raw) return;
  static const char seq[] = "\x1b[?25h\x1b[?1049l";  // show cursor, leave alt screen
  term_write(seq, sizeof(seq) - 1);
  tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig);
  g_raw = false;
}

static void on_winch(int) { g_resized = 1; }

static void on_fatal_signal(int sig) {
  term_leave_raw();
  signal(sig, SIG_DFL);
  raise(sig);
}

bool term_enter_raw() {
  if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &g_orig) != 0) return false;

  termios t = g_orig;
  t.c_iflag &= ~(tcflag_t)(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
  t.c_oflag &= ~(tcflag_t)(OPOST);
  t.c_cflag |= CS8;
  t.c_lflag &= ~(tcflag_t)(ECHO | ICANON | IEXTEN | ISIG);
  t.c_cc[VMIN] = 1;   // block until at least 1 byte: 0% CPU while idle
  t.c_cc[VTIME] = 0;
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &t) != 0) return false;
  g_raw = true;
  atexit(term_leave_raw);

  struct sigaction sa = {};
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;  // no SA_RESTART: poll() must be interrupted by SIGWINCH
  sa.sa_handler = on_winch;
  sigaction(SIGWINCH, &sa, nullptr);
  sa.sa_handler = on_fatal_signal;
  sigaction(SIGTERM, &sa, nullptr);
  sigaction(SIGHUP, &sa, nullptr);

  static const char seq[] = "\x1b[?1049h\x1b[2J\x1b[H";  // alt screen, clear
  term_write(seq, sizeof(seq) - 1);
  return true;
}

bool term_size(int* rows, int* cols) {
  winsize ws;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0 || ws.ws_row == 0) {
    *rows = 24;
    *cols = 80;
    return false;
  }
  *rows = ws.ws_row;
  *cols = ws.ws_col;
  return true;
}

// 1 = got a byte, 0 = timeout, -1 = interrupted by a signal, -2 = EOF/error
static int read_byte(unsigned char* c, int timeout_ms) {
  if (g_ipos < g_ilen) {
    *c = g_ibuf[g_ipos++];
    return 1;
  }
  pollfd pfd = {STDIN_FILENO, POLLIN, 0};
  int r = poll(&pfd, 1, timeout_ms);
  if (r < 0) return errno == EINTR ? -1 : -2;
  if (r == 0) return 0;
  ssize_t n = read(STDIN_FILENO, g_ibuf, sizeof(g_ibuf));
  if (n > 0) {
    g_ilen = (size_t)n;
    g_ipos = 0;
    *c = g_ibuf[g_ipos++];
    return 1;
  }
  if (n < 0 && errno == EINTR) return -1;
  return -2;
}

static int parse_escape() {
  unsigned char a, b;
  if (read_byte(&a, 30) != 1) return KEY_ESC;  // lone Escape key

  if (a == '[') {
    if (read_byte(&b, 30) != 1) return KEY_NONE;
    int num = 0;
    bool semi = false;
    unsigned char f = b;
    while (f < 0x40) {  // parameter bytes
      if (f >= '0' && f <= '9') {
        if (!semi) num = num * 10 + (f - '0');
      } else if (f == ';') {
        semi = true;  // ignore modifiers (Ctrl/Shift+arrow act as plain arrow)
      }
      if (read_byte(&f, 30) != 1) return KEY_NONE;
    }
    switch (f) {
      case 'A': return KEY_UP;
      case 'B': return KEY_DOWN;
      case 'C': return KEY_RIGHT;
      case 'D': return KEY_LEFT;
      case 'H': return KEY_HOME;
      case 'F': return KEY_END;
      case '~':
        switch (num) {
          case 1: case 7: return KEY_HOME;
          case 4: case 8: return KEY_END;
          case 3: return KEY_DELETE;
          case 5: return KEY_PGUP;
          case 6: return KEY_PGDN;
        }
    }
    return KEY_NONE;
  }
  if (a == 'O') {
    if (read_byte(&b, 30) != 1) return KEY_NONE;
    switch (b) {
      case 'A': return KEY_UP;
      case 'B': return KEY_DOWN;
      case 'C': return KEY_RIGHT;
      case 'D': return KEY_LEFT;
      case 'H': return KEY_HOME;
      case 'F': return KEY_END;
    }
  }
  return KEY_NONE;  // Alt+key etc: not handled yet
}

static int decode_utf8(unsigned char c) {
  int len, cp;
  if ((c & 0xE0) == 0xC0) { len = 1; cp = c & 0x1F; }
  else if ((c & 0xF0) == 0xE0) { len = 2; cp = c & 0x0F; }
  else if ((c & 0xF8) == 0xF0) { len = 3; cp = c & 0x07; }
  else return KEY_NONE;
  for (int i = 0; i < len; i++) {
    unsigned char b;
    if (read_byte(&b, 30) != 1 || (b & 0xC0) != 0x80) return KEY_NONE;
    cp = (cp << 6) | (b & 0x3F);
  }
  return cp;
}

int term_read_key() {
  unsigned char c;
  for (;;) {
    if (g_resized) {
      g_resized = 0;
      return KEY_RESIZE;
    }
    int r = read_byte(&c, -1);
    if (r == 1) break;
    if (r == -1) continue;  // signal: loop re-checks g_resized
    return KEY_EOF;
  }
  if (c == 27) return parse_escape();
  if (c == 8) return KEY_BACKSPACE;  // Ctrl-H: some terminals send it for Backspace
  if (c < 0x80) return c;
  return decode_utf8(c);
}
