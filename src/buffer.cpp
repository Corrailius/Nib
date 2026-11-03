#include "buffer.h"

#include <stdlib.h>
#include <string.h>

bool buf_init(Buffer* b) {
  b->cap = 1024;
  b->data = (char*)malloc(b->cap);
  b->gap_start = 0;
  b->gap_end = b->cap;
  return b->data != nullptr;
}

void buf_free(Buffer* b) {
  free(b->data);
  b->data = nullptr;
  b->cap = b->gap_start = b->gap_end = 0;
}

static void move_gap(Buffer* b, size_t pos) {
  if (pos < b->gap_start) {
    size_t n = b->gap_start - pos;
    memmove(b->data + b->gap_end - n, b->data + pos, n);
    b->gap_start -= n;
    b->gap_end -= n;
  } else if (pos > b->gap_start) {
    size_t n = pos - b->gap_start;
    memmove(b->data + b->gap_start, b->data + b->gap_end, n);
    b->gap_start += n;
    b->gap_end += n;
  }
}

bool buf_reserve(Buffer* b, size_t need) {
  size_t gap = b->gap_end - b->gap_start;
  if (gap >= need) return true;

  size_t len = buf_len(b);
  size_t newcap = b->cap * 2;
  if (newcap < len + need + 64) newcap = len + need + 64;

  char* nd = (char*)malloc(newcap);
  if (!nd) return false;
  size_t tail = b->cap - b->gap_end;
  memcpy(nd, b->data, b->gap_start);
  memcpy(nd + newcap - tail, b->data + b->gap_end, tail);
  free(b->data);
  b->data = nd;
  b->gap_end = newcap - tail;
  b->cap = newcap;
  return true;
}

bool buf_insert(Buffer* b, size_t pos, const char* s, size_t n) {
  if (pos > buf_len(b)) return false;
  if (!buf_reserve(b, n)) return false;
  move_gap(b, pos);
  memcpy(b->data + b->gap_start, s, n);
  b->gap_start += n;
  return true;
}

void buf_delete(Buffer* b, size_t pos, size_t n) {
  size_t len = buf_len(b);
  if (pos >= len) return;
  if (n > len - pos) n = len - pos;
  move_gap(b, pos);
  b->gap_end += n;  // the deleted bytes simply become part of the gap
}
