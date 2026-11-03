#pragma once
#include <stddef.h>

// Gap buffer: text lives in one array with a movable "gap" at the cursor.
// Inserts/deletes at the cursor are O(1); moving far away costs one memmove.
struct Buffer {
  char* data;
  size_t cap;        // total allocated bytes
  size_t gap_start;  // first byte of the gap
  size_t gap_end;    // first byte after the gap
};

bool buf_init(Buffer* b);
void buf_free(Buffer* b);
bool buf_reserve(Buffer* b, size_t need);  // make sure the gap is >= need bytes

inline size_t buf_len(const Buffer* b) { return b->cap - (b->gap_end - b->gap_start); }
inline char buf_at(const Buffer* b, size_t i) {
  return b->data[i < b->gap_start ? i : i + (b->gap_end - b->gap_start)];
}

bool buf_insert(Buffer* b, size_t pos, const char* s, size_t n);
void buf_delete(Buffer* b, size_t pos, size_t n);  // delete n bytes after pos
