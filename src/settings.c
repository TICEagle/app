#include <ti/getcsc.h>

#include "app.h"
#include "store.h"
#include "text.h"
#include "ui.h"

#define LIST_Y 24
#define ROW_H 34
#define NAME_X 12
#define SWITCH_X 284
#define INFO_Y 104
#define KILOBYTE 1024ul
#define LINE_SIZE 48

static void draw_stat(int y, const char *label, const char *pattern, uint32_t value)
{
  char line[LINE_SIZE];
  text_format(line, LINE_SIZE, pattern, value);
  ui_text(NAME_X, y, C_MUTED, label, UI_WIDTH);
  ui_text(UI_WIDTH - UI_PAD - ui_width(line), y, C_FG, line, UI_WIDTH);
}

static void draw(void)
{
  static const char *const labels[5] = {"Change", NULL, NULL, NULL, "Back"};
  int edge = UI_WIDTH - UI_PAD - NAME_X;
  ui_screen("Settings", NULL);
  ui_row(LIST_Y, ROW_H, true);
  ui_bold(NAME_X, LIST_Y + 6, C_FG, "Show pre-releases", edge);
  ui_text(NAME_X, LIST_Y + 18, C_MUTED, "Test versions that authors publish early", SWITCH_X - NAME_X - UI_PAD);
  ui_switch(SWITCH_X, LIST_Y + 11, settings.prereleases);
  ui_text(UI_PAD, INFO_Y, C_MUTED, "This calculator", UI_WIDTH);
  draw_stat(INFO_Y + UI_LINE + 4, "Free RAM", "%lu KB", store_free_ram() / KILOBYTE);
  draw_stat(INFO_Y + 2 * UI_LINE + 4, "Free archive", "%lu KB", store_free_archive() / KILOBYTE);
  draw_stat(INFO_Y + 3 * UI_LINE + 4, "Installed projects", "%lu", db.project_count);
  draw_stat(INFO_Y + 4 * UI_LINE + 4, "CEagle version", APP_VERSION, 0);
  draw_stat(INFO_Y + 5 * UI_LINE + 4, "Server", APP_SERVER, 0);
  ui_footer(labels);
}

uint8_t settings_run(void)
{
  for (;;) {
    ui_backdrop(draw);
    draw();
    ui_show();
    switch (ui_key()) {
    case sk_Enter:
    case sk_2nd:
    case sk_Yequ:
      settings.prereleases = !settings.prereleases;
      if (!store_save_settings()) ui_message(TONE_WARN, "Settings", "Not enough free RAM to save the settings.");
      ws_holds = WS_EMPTY;
      break;
    case sk_Clear:
    case sk_Graph:
    case sk_Mode: return SCREEN_BROWSE;
    }
  }
}
