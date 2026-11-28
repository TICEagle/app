#include <fileioc.h>
#include <string.h>
#include <ti/getcsc.h>

#include "app.h"
#include "net.h"
#include "store.h"
#include "text.h"
#include "ui.h"

#define LIST_Y 24
#define ROW_H 25
#define VISIBLE ((UI_FOOTER - LIST_Y) / ROW_H)
#define NAME_X 12
#define HASH_STEP 2048u
#define LINE_SIZE 64
#define TEXT_SIZE 64
#define VAT_TYPE_MASK 0x1F

static uint8_t selected, top;

static bool wanted(uint8_t type, const char *name)
{
  return (type == VAR_PROGRAM || type == VAR_PROTECTED || type == VAR_APPVAR) &&
         var_valid(type, (const uint8_t *)name, strlen(name));
}

static uint32_t collect(scan_t *scan)
{
  void *vat = NULL;
  const char *found;
  const uint8_t *raw;
  uint8_t type;
  uint32_t total = 0;
  while ((found = ti_DetectAny(&vat, NULL, &type))) {
    uint8_t name[VAR_NAME_SIZE] = {0};
    type &= VAT_TYPE_MASK;
    if (!wanted(type, found)) continue;
    memcpy(name, found, strlen(found));
    uint32_t size = store_raw(type, name, &raw);
    if (!size || size > VAR_RAW_MAX || db_find_file(&db, type, name)) continue;
    if (scan->count == SCAN_MAX) {
      scan->full = true;
      break;
    }
    match_t *m = &scan->items[scan->count++];
    m->type = type;
    memcpy(m->name, name, VAR_NAME_SIZE);
    total += size;
  }
  return total;
}

static bool hash(match_t *m, uint32_t *done, uint32_t total)
{
  struct tls_sha256_context sha;
  const uint8_t *raw;
  uint32_t size = store_raw(m->type, m->name, &raw);
  tls_sha256_init(&sha);
  while (size) {
    uint32_t n = size < HASH_STEP ? size : HASH_STEP;
    tls_sha256_update(&sha, raw, n);
    raw += n;
    size -= n;
    *done += n;
    ui_progress(*done, total);
    if (os_GetCSC() == sk_Clear) return false;
  }
  tls_sha256_digest(&sha, m->sha256);
  return true;
}

static bool scan(void)
{
  scan_t *s = &ws.scan;
  uint32_t done = 0, total;
  memset(s, 0, sizeof(*s));
  ws_holds = WS_SCAN;
  ui_busy("Find", "Reading the programs and appvars on your calculator...");
  total = collect(s);
  for (uint8_t i = 0; i < s->count; i++)
    if (!hash(&s->items[i], &done, total)) return false;
  ui_busy("Find", "Asking CEagle which projects they come from...");
  for (s->start = 0; s->start < s->count; s->start += LOOKUP_BATCH) {
    api_lookup_path(s);
    json_init(&json, api_lookup, s);
    uint8_t result = net_get_json(s->path, &json);
    if (result != NET_OK) {
      show_net_error("Can't find projects", result);
      return false;
    }
  }
  api_lookup_keep(s);
  return true;
}

static void draw(void)
{
  static const char *const labels[5] = {"Track", NULL, NULL, NULL, "Back"};
  char name[VAR_DISPLAY_SIZE], line[LINE_SIZE];
  int edge = UI_WIDTH - UI_PAD - 4;
  uint8_t count = ws_holds == WS_SCAN ? ws.scan.count : 0;
  text_format(line, LINE_SIZE, "%u found", count);
  ui_screen("Found", line);
  for (uint8_t i = 0; i < VISIBLE && top + i < count; i++) {
    const match_t *m = &ws.scan.items[top + i];
    int y = LIST_Y + i * ROW_H, w = ui_width(m->version);
    var_display(name, m->type, m->name);
    ui_row(y, ROW_H, top + i == selected);
    ui_bold(NAME_X, y + 4, C_FG, name, edge - NAME_X - w - UI_PAD);
    ui_text(edge - w, y + 4, C_MUTED, m->version, w);
    text_format(line, LINE_SIZE, "Same as %s on CEagle", m->slug);
    ui_text(NAME_X, y + 14, C_MUTED, line, edge - NAME_X);
  }
  ui_scrollbar(LIST_Y, VISIBLE * ROW_H, top, VISIBLE, count);
  ui_footer(labels);
}

void adopt_run(void)
{
  char text[TEXT_SIZE];
  match_t chosen;
  selected = top = 0;
  if (!scan()) return;
  if (ws.scan.full) {
    text_format(text, TEXT_SIZE, "CEagle checked only the first %u programs and appvars.", SCAN_MAX);
    ui_message(TONE_WARN, "Too many files", text);
  }
  if (!ws.scan.count) {
    ui_message(TONE_INFO, "Nothing found", "None of your untracked programs and appvars match a release on CEagle.");
    return;
  }
  ui_backdrop(draw);
  for (;;) {
    draw();
    ui_show();
    switch (ui_key()) {
    case sk_Up:
      if (selected) selected--;
      if (selected < top) top = selected;
      break;
    case sk_Down:
      if (selected + 1 < ws.scan.count) selected++;
      if (selected >= top + VISIBLE) top++;
      break;
    case sk_Enter:
    case sk_2nd:
    case sk_Yequ:
      chosen = ws.scan.items[selected];
      install_project(chosen.slug, true, &chosen);
      return;
    case sk_Clear:
    case sk_Graph:
    case sk_Mode: return;
    }
  }
}
