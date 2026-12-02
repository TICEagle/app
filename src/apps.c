#include <appinst.h>
#include <string.h>

#include "app.h"
#include "store.h"
#include "text.h"
#include "ui.h"
#include "var.h"

#define TEXT_SIZE 200

static char text[TEXT_SIZE];

static bool is_program(const plan_file_t *f) { return f->type == VAR_PROGRAM || f->type == VAR_PROTECTED; }

static bool is_self(const char *program) { return !strcmp(program, APP_PROGRAM); }

bool apps_payload(const plan_file_t *f, const uint8_t **payload, size_t *length)
{
  const uint8_t *raw;
  if (!is_program(f)) return false;
  uint32_t size = store_raw(f->type, f->name, &raw);
  return size >= 2 && appinst_find(raw + 2, size - 2, payload, length);
}

static bool install_one(const plan_file_t *f, const char *program)
{
  const uint8_t *payload;
  size_t length;
  char app[APPINST_NAME_SIZE + 1] = "";
  if (!apps_payload(f, &payload, &length)) return false;
  text_format(text, TEXT_SIZE, "Writing the app in prgm%s to flash...", program);
  ui_busy("Installing app", text);
  uint8_t result = appinst_install(payload, length, app);
  switch (result) {
  case APPINST_INSTALLED:
    if (is_self(program)) return true;
    text_format(text, TEXT_SIZE, "The app %s is installed. Open it with the apps key.", app);
    ui_message(TONE_OK, "App installed", text);
    return false;
  case APPINST_SAME: return false;
  case APPINST_UNSUPPORTED:
    text_format(text, TEXT_SIZE,
                "CEagle can't write apps on this calculator. Quit CEagle and run prgm%s to install it.", program);
    break;
  case APPINST_NO_ROOM:
    text_format(text, TEXT_SIZE,
                "There isn't enough free archive for the app in prgm%s. Delete something, run GarbageCollect, then "
                "run prgm%s.",
                program, program);
    break;
  case APPINST_WRITE_FAILED:
    text_format(text, TEXT_SIZE, "Writing the app %s to flash failed. Quit CEagle and run prgm%s to try again.", app,
                program);
    break;
  case APPINST_MISSING_PART:
    text_format(text, TEXT_SIZE, "A part of the app in prgm%s is missing. Install it again.", program);
    break;
  default: text_format(text, TEXT_SIZE, "The app in prgm%s is damaged. Install it again.", program);
  }
  ui_message(TONE_BAD, "App not installed", text);
  return false;
}

bool apps_install(const plan_t *plan)
{
  char program[VAR_DISPLAY_SIZE];
  const plan_file_t *self = NULL;
  for (uint8_t i = 0; i < plan->file_count; i++) {
    const plan_file_t *f = &plan->files[i];
    if (!(f->flags & FILE_DOWNLOAD) || !is_program(f)) continue;
    var_display(program, f->type, f->name);
    if (is_self(program)) self = f;
    else install_one(f, program);
  }
  return self && install_one(self, APP_PROGRAM);
}
