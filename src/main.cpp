// recludium - minimal terminal text editor (skeleton).
// Platform-independent: talks to the OS only through platform.h.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "buffer.h"
#include "keys.h"
#include "platform.h"

// ---------- growable output buffer: one write() per frame ----------
struct Out {
  char* p;
  size_t n, cap;
};

static void out_add(Out* o, const char* s, size_t n) {
  if (o->n + n > o->cap) {
    size_t nc = o->cap ? o->cap * 2 : 4096;
    while (nc < o->n + n) nc *= 2;
    char* np = (char*)realloc(o->p, nc);
    if (!np) return;
    o->p = np;
    o->cap = nc;
  }
  memcpy(o->p + o->n, s, n);
  o->n += n;
}
static void out_str(Out* o, const char* s) { out_add(o, s, strlen(s)); }
static void out_char(Out* o, char c) { out_add(o, &c, 1); }

// ---------- editor state ----------
struct Editor {
  Buffer b;
  size_t cur;        // cursor = byte offset in the buffer
  int rows, cols;    // terminal size
  int rowoff, coloff;  // scroll position
  int goal;          // remembered column for up/down (-1 = unset)
  const char* filename;
  bool dirty;
  bool crlf;         // file used \r\n: preserved on save
  bool quit_warned;
  char msg[80];
  Out out;
};

static const int TABW = 8;

static inline bool is_cont(unsigned char c) { return (c & 0xC0) == 0x80; }
static inline char at(const Editor* e, size_t i) { return buf_at(&e->b, i); }

static size_t line_start(const Editor* e, size_t pos) {
  while (pos > 0 && at(e, pos - 1) != '\n') pos--;
  return pos;
}
static size_t line_end(const Editor* e, size_t pos) {
  size_t n = buf_len(&e->b);
  while (pos < n && at(e, pos) != '\n') pos++;
  return pos;
}
static size_t prev_char(const Editor* e, size_t pos) {
  if (pos == 0) return 0;
  pos--;
  while (pos > 0 && is_cont((unsigned char)at(e, pos))) pos--;
  return pos;
}
static size_t next_char(const Editor* e, size_t pos) {
  size_t n = buf_len(&e->b);
  if (pos >= n) return n;
  pos++;
  while (pos < n && is_cont((unsigned char)at(e, pos))) pos++;
  return pos;
}
// Display column of `pos` on the line beginning at `ls` (tabs expanded).
// NOTE: wide chars (CJK/emoji) count as 1 column for now.
static int disp_col(const Editor* e, size_t ls, size_t pos) {
  int col = 0;
  for (size_t i = ls; i < pos; i++) {
    unsigned char c = (unsigned char)at(e, i);
    if (is_cont(c)) continue;
    col += (c == '\t') ? TABW - col % TABW : 1;
  }
  return col;
}
static size_t pos_at_col(const Editor* e, size_t ls, int goal) {
  size_t n = buf_len(&e->b), i = ls;
  int col = 0;
  while (i < n && at(e, i) != '\n' && col < goal) {
    unsigned char c = (unsigned char)at(e, i);
    col += (c == '\t') ? TABW - col % TABW : 1;
    i = next_char(e, i);
  }
  return i;
}

static void set_msg(Editor* e, const char* m) { snprintf(e->msg, sizeof(e->msg), "%s", m); }

// ---------- rendering ----------
// nano-style shortcut row: inverse key, then its label
static void legend(Out* o, const char* const* k, const char* const* l, int n, int cols) {
  const int W = 18;
  int used = 0;
  for (int i = 0; i < n && used + W <= cols; i++) {
    out_str(o, "\x1b[7m");
    out_str(o, k[i]);
    out_str(o, "\x1b[m");
    out_char(o, ' ');
    out_str(o, l[i]);
    int pad = W - (int)strlen(k[i]) - 1 - (int)strlen(l[i]);
    for (int j = 0; j < pad; j++) out_char(o, ' ');
    used += W;
  }
}

// TODO: line/offset scans are O(file size) per frame. Fine for small files;
// replace with a cached line index when you want huge-file support.
static void render(Editor* e) {
  Out* o = &e->out;
  o->n = 0;
  int textrows = e->rows - 4;  // title bar + message line + 2 legend rows
  if (textrows < 1) textrows = 1;
  size_t n = buf_len(&e->b);

  size_t ls = line_start(e, e->cur);
  int line = 0;
  for (size_t i = 0; i < ls; i++)
    if (at(e, i) == '\n') line++;
  int col = disp_col(e, ls, e->cur);

  if (line < e->rowoff) e->rowoff = line;
  if (line >= e->rowoff + textrows) e->rowoff = line - textrows + 1;
  if (col < e->coloff) e->coloff = col;
  if (col >= e->coloff + e->cols) e->coloff = col - e->cols + 1;

  out_str(o, "\x1b[?25l\x1b[H");

  // title bar (top)
  {
    char t[200], r[40];
    snprintf(t, sizeof(t), "  recludium 0.1     %s%s", e->filename ? e->filename : "New Buffer",
             e->dirty ? "  Modified" : "");
    snprintf(r, sizeof(r), "Ln %d, Col %d  ", line + 1, col + 1);
    int tl = (int)strlen(t), rl = (int)strlen(r);
    if (tl > e->cols) tl = e->cols;
    out_str(o, "\x1b[7m");
    out_add(o, t, (size_t)tl);
    int pad = e->cols - tl;
    if (rl <= pad) {
      for (int i = 0; i < pad - rl; i++) out_char(o, ' ');
      out_str(o, r);
    } else {
      for (int i = 0; i < pad; i++) out_char(o, ' ');
    }
    out_str(o, "\x1b[m\r\n");
  }

  size_t pos = 0;
  for (int ln = 0; ln < e->rowoff && pos < n; pos++)
    if (at(e, pos) == '\n') ln++;

  bool more = true;
  for (int r = 0; r < textrows; r++) {
    if (more) {
      int c = 0;
      bool vis = false;
      while (pos < n) {
        unsigned char ch = (unsigned char)at(e, pos);
        if (ch == '\n') break;
        if (is_cont(ch)) {  // continuation byte of a UTF-8 char
          if (vis) out_char(o, (char)ch);
          pos++;
          continue;
        }
        int w = (ch == '\t') ? TABW - c % TABW : 1;
        char shown = (ch == '\t') ? ' ' : ((ch < 32 || ch == 127) ? '?' : (char)ch);
        vis = false;
        for (int k = 0; k < w; k++) {
          int x = c + k;
          if (x >= e->coloff && x < e->coloff + e->cols) {
            out_char(o, shown);
            vis = true;
          }
        }
        c += w;
        pos++;
      }
      if (pos < n) pos++;  // skip '\n'
      else more = false;
    }
    out_str(o, "\x1b[K\r\n");
  }

  // message line (centered, in brackets, like nano)
  {
    char m[100];
    int ml = 0;
    if (e->msg[0]) ml = snprintf(m, sizeof(m), "[ %s ]", e->msg);
    if (ml > e->cols) ml = e->cols;
    for (int i = 0; i < (e->cols - ml) / 2; i++) out_char(o, ' ');
    if (ml) {
      out_str(o, "\x1b[7m");
      out_add(o, m, (size_t)ml);
      out_str(o, "\x1b[m");
    }
    out_str(o, "\x1b[K\r\n");
  }

  // shortcut legend (bottom two rows)
  static const char* const k1[] = {"^O", "^S", "^X"};
  static const char* const l1[] = {"Write Out", "Save", "Exit"};
  static const char* const k2[] = {"Home", "End", "PgUp", "PgDn"};
  static const char* const l2[] = {"Line Start", "Line End", "Prev Page", "Next Page"};
  legend(o, k1, l1, 3, e->cols);
  out_str(o, "\x1b[K\r\n");
  legend(o, k2, l2, 4, e->cols);
  out_str(o, "\x1b[K");

  char cb[32];
  int cn = snprintf(cb, sizeof(cb), "\x1b[%d;%dH\x1b[?25h", line - e->rowoff + 2, col - e->coloff + 1);
  out_add(o, cb, (size_t)cn);

  term_write(o->p, o->n);  // the single write for this frame
}

// ---------- file I/O ----------
static void load_file(Editor* e, const char* path) {
  FILE* f = fopen(path, "rb");  // "rb": no newline translation on Windows
  if (!f) {
    set_msg(e, "New file");
    return;
  }
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  fseek(f, 0, SEEK_SET);
  Buffer* b = &e->b;
  if (sz > 0 && buf_reserve(b, (size_t)sz)) {
    // read straight into the gap, no temporary copy
    size_t got = fread(b->data + b->gap_start, 1, (size_t)sz, f);
    b->gap_start += got;
    // detect CRLF from the first line break, then store as plain \n
    for (size_t i = 0; i < b->gap_start; i++) {
      if (b->data[i] == '\n') {
        e->crlf = (i > 0 && b->data[i - 1] == '\r');
        break;
      }
    }
    if (e->crlf) {
      size_t j = 0, end = b->gap_start;
      for (size_t i = 0; i < end; i++) {
        if (b->data[i] == '\r' && i + 1 < end && b->data[i + 1] == '\n') continue;
        b->data[j++] = b->data[i];
      }
      b->gap_start = j;
    }
  }
  fclose(f);
}

static void save_file(Editor* e) {
  if (!e->filename) {
    set_msg(e, "No file name: start with  recludium <file>");
    return;
  }
  FILE* f = fopen(e->filename, "wb");
  if (!f) {
    set_msg(e, "Save failed: cannot open file");
    return;
  }
  // TODO: write to a temp file and rename, so a crash can't corrupt the original
  size_t n = buf_len(&e->b);
  for (size_t i = 0; i < n; i++) {
    char c = at(e, i);
    if (c == '\n' && e->crlf) fputc('\r', f);
    fputc(c, f);
  }
  bool ok = fflush(f) == 0 && ferror(f) == 0;
  ok = (fclose(f) == 0) && ok;
  if (ok) {
    e->dirty = false;
    set_msg(e, "Saved");
  } else {
    set_msg(e, "Save failed: write error");
  }
}

// ---------- editing ----------
static size_t utf8_encode(int cp, char* o) {
  if (cp < 0x80) { o[0] = (char)cp; return 1; }
  if (cp < 0x800) { o[0] = (char)(0xC0 | (cp >> 6)); o[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
  if (cp < 0x10000) {
    o[0] = (char)(0xE0 | (cp >> 12)); o[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
    o[2] = (char)(0x80 | (cp & 0x3F)); return 3;
  }
  o[0] = (char)(0xF0 | (cp >> 18)); o[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
  o[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); o[3] = (char)(0x80 | (cp & 0x3F));
  return 4;
}

static void insert_bytes(Editor* e, const char* s, size_t n) {
  if (buf_insert(&e->b, e->cur, s, n)) {
    e->cur += n;
    e->dirty = true;
  }
}

static void move_lines(Editor* e, int delta) {
  if (e->goal < 0) e->goal = disp_col(e, line_start(e, e->cur), e->cur);
  size_t n = buf_len(&e->b);
  for (; delta < 0; delta++) {
    size_t ls = line_start(e, e->cur);
    if (ls == 0) break;
    e->cur = line_start(e, ls - 1);
  }
  for (; delta > 0; delta--) {
    size_t le = line_end(e, e->cur);
    if (le >= n) break;
    e->cur = le + 1;
  }
  e->cur = pos_at_col(e, line_start(e, e->cur), e->goal);
}

// returns false when the editor should exit
static bool handle_key(Editor* e, int k) {
  if (k == KEY_EOF) return false;
  if (k == KEY_RESIZE) {
    term_size(&e->rows, &e->cols);
    return true;
  }
  if (k == KEY_NONE) return true;

  bool vertical = (k == KEY_UP || k == KEY_DOWN || k == KEY_PGUP || k == KEY_PGDN);
  if (!vertical) e->goal = -1;
  if (k != KEY_CTRL_Q && k != KEY_CTRL_X) e->quit_warned = false;
  e->msg[0] = 0;
  int page = e->rows > 6 ? e->rows - 5 : 1;

  switch (k) {
    case KEY_CTRL_X:
    case KEY_CTRL_Q:
      if (e->dirty && !e->quit_warned) {
        set_msg(e, "Unsaved changes! Press Ctrl-X again to exit");
        e->quit_warned = true;
        return true;
      }
      return false;
    case KEY_CTRL_O:
    case KEY_CTRL_S: save_file(e); break;
    case KEY_LEFT: e->cur = prev_char(e, e->cur); break;
    case KEY_RIGHT: e->cur = next_char(e, e->cur); break;
    case KEY_UP: move_lines(e, -1); break;
    case KEY_DOWN: move_lines(e, 1); break;
    case KEY_PGUP: move_lines(e, -page); break;
    case KEY_PGDN: move_lines(e, page); break;
    case KEY_HOME: e->cur = line_start(e, e->cur); break;
    case KEY_END: e->cur = line_end(e, e->cur); break;
    case KEY_ENTER: insert_bytes(e, "\n", 1); break;
    case KEY_TAB: insert_bytes(e, "\t", 1); break;
    case KEY_BACKSPACE:
      if (e->cur > 0) {
        size_t p = prev_char(e, e->cur);
        buf_delete(&e->b, p, e->cur - p);
        e->cur = p;
        e->dirty = true;
      }
      break;
    case KEY_DELETE:
      if (e->cur < buf_len(&e->b)) {
        buf_delete(&e->b, e->cur, next_char(e, e->cur) - e->cur);
        e->dirty = true;
      }
      break;
    default:
      if (k >= 32 && k < KEY_SPECIAL_BASE && k != 127) {
        char tmp[4];
        size_t n = utf8_encode(k, tmp);
        insert_bytes(e, tmp, n);
      }
      break;  // other Ctrl+key: ignored for now
  }
  return true;
}

int main(int argc, char** argv) {
  Editor e;
  memset(&e, 0, sizeof(e));
  e.goal = -1;
  if (!buf_init(&e.b)) return 1;

  if (argc > 1) {
    e.filename = argv[1];
    load_file(&e, argv[1]);
  }

  if (!term_enter_raw()) {
    fprintf(stderr, "recludium: needs an interactive terminal\n");
    return 1;
  }
  term_size(&e.rows, &e.cols);

  for (;;) {
    render(&e);
    if (!handle_key(&e, term_read_key())) break;
  }

  term_leave_raw();
  free(e.out.p);
  buf_free(&e.b);
  return 0;
}
