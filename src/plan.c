#include <string.h>

#include "plan.h"
#include "text.h"

#define HAVE_PREFIX "&have="
#define HAVE_ENTRY_SIZE 40
#define LIBLOAD_RAW_MIN 5

static const char hex_digits[] = "0123456789abcdef";

static uint8_t problem(plan_t *plan, uint8_t error, const plan_file_t *f, const char *owner)
{
  size_t n;
  var_display(plan->problem, f->type, f->name);
  if (owner) {
    n = strlen(plan->problem);
    plan->problem[n] = ' ';
    strcpy(plan->problem + n + 1, owner);
  }
  return plan->error = error;
}

static uint8_t classify(plan_t *plan, db_t *db, plan_file_t *f, var_probe_t probe)
{
  plan_project_t *p = &plan->projects[f->project];
  db_file_t *owned = db_find_file(db, f->type, f->name);
  if (owned) {
    const char *owner = db->projects[owned->project].slug;
    if (strcmp(owner, p->slug)) return problem(plan, PLAN_E_OWNED, f, owner);
    f->flags |= FILE_RECORDED;
    f->flags |= memcmp(owned->sha256, f->sha256, SHA_SIZE) ? FILE_DOWNLOAD : FILE_SKIP;
    return PLAN_OK;
  }
  uint8_t found = probe(f->type, f->name, f->sha256);
  bool replaceable = plan->adopting || strcmp(p->slug, plan->root);
  if (found == PROBE_ABSENT) {
    f->flags |= FILE_DOWNLOAD;
    return PLAN_OK;
  }
  if (found == PROBE_SAME) f->flags |= FILE_ADOPT;
  else if (found == PROBE_LIBRARY || (found == PROBE_DIFFERENT && replaceable)) {
    f->flags |= FILE_DOWNLOAD | FILE_ASK;
    plan->replace_asks++;
    var_display(plan->problem, f->type, f->name);
  } else if (found == PROBE_SELF && !strcmp(p->slug, "ceagle")) f->flags |= FILE_DOWNLOAD;
  else return problem(plan, PLAN_E_EXISTS, f, NULL);
  p->flags |= PROJECT_PREEXISTING;
  return PLAN_OK;
}

bool plan_in_pass(const plan_file_t *f, uint8_t project, uint8_t pass)
{ return f->project == project && (f->flags & FILE_ARCHIVED ? 0 : 1) == pass; }

static uint32_t ram_peak(const plan_t *plan)
{
  uint32_t resident = 0, peak = 0;
  for (uint8_t i = 0; i < plan->project_count; i++)
    for (uint8_t pass = 0; pass < PLAN_PASSES; pass++)
      for (uint8_t j = 0; j < plan->file_count; j++) {
        const plan_file_t *f = &plan->files[j];
        if (!(f->flags & FILE_DOWNLOAD) || !plan_in_pass(f, i, pass)) continue;
        resident += PLAN_VAR_OVERHEAD;
        uint32_t during = resident + f->raw_size;
        if (!(f->flags & FILE_ARCHIVED)) resident = during;
        if (during > peak) peak = during;
      }
  return peak;
}

uint8_t plan_check(plan_t *plan, db_t *db, var_probe_t probe)
{
  uint16_t new_files = 0;
  uint8_t new_projects = 0;
  plan->ram_needed = PLAN_RAM_RESERVE;
  plan->archive_needed = 0;
  plan->download_bytes = 0;
  plan->downloads = 0;
  plan->replace_asks = 0;
  for (uint8_t i = 0; i < plan->project_count; i++) {
    plan->projects[i].db = db_find(db, plan->projects[i].slug);
    plan->projects[i].flags &= PROJECT_INSTALLED;
    new_projects += plan->projects[i].db == DB_NONE && !(plan->projects[i].flags & PROJECT_INSTALLED);
  }
  for (uint8_t i = 0; i < plan->file_count; i++) {
    plan_file_t *f = &plan->files[i];
    f->flags &= FILE_ARCHIVED;
    if (classify(plan, db, f, probe)) return plan->error;
    if (!(f->flags & FILE_RECORDED) && !(f->flags & FILE_SKIP)) new_files++;
    if (!(f->flags & FILE_DOWNLOAD)) continue;
    plan->downloads++;
    plan->download_bytes += f->raw_size;
    if (f->flags & FILE_ARCHIVED) plan->archive_needed += f->raw_size + PLAN_VAR_OVERHEAD;
  }
  plan->ram_needed += ram_peak(plan);
  if (db->project_count + new_projects > DB_MAX_PROJECTS || db->file_count + new_files > DB_MAX_FILES)
    return plan->error = PLAN_E_DB_FULL;
  return PLAN_OK;
}

bool plan_have(const plan_t *plan, char *out, size_t size, raw_probe_t probe)
{
  size_t start = strlen(out), first = start + strlen(HAVE_PREFIX), n = first;
  char entry[HAVE_ENTRY_SIZE];
  const uint8_t *raw;
  if (first >= size) return false;
  memcpy(out + start, HAVE_PREFIX, strlen(HAVE_PREFIX));
  for (uint8_t i = 0; i < plan->app_count + plan->file_count; i++) {
    const plan_file_t *f = i < plan->app_count ? NULL : &plan->files[i - plan->app_count];
    const uint8_t *name = f ? f->name : (const uint8_t *)plan->apps[i];
    uint8_t type = f ? f->type : VAR_APP;
    size_t length = f ? var_name_length(type, name) : strlen(plan->apps[i]), e = 0;
    if (f && !strcmp(plan->projects[f->project].slug, plan->root)) continue;
    uint32_t raw_size = probe(type, name, &raw);
    if (!raw_size) continue;
    bool library = f && f->flags & FILE_LIBLOAD && type == VAR_APPVAR && raw_size >= LIBLOAD_RAW_MIN &&
                   raw[2] == VAR_LIBRARY_MARKER && raw[3] == VAR_OPTIONAL_LIBRARY_MARKER;
    if (n != first) entry[e++] = ',';
    for (size_t j = 0; j < length; j++) {
      entry[e++] = hex_digits[name[j] >> 4];
      entry[e++] = hex_digits[name[j] & 15];
    }
    e += text_format(entry + e, HAVE_ENTRY_SIZE - e, library ? ".%u.%lu.%u" : ".%u.%lu", type, (unsigned long)raw_size,
                     library ? raw[4] : 0);
    if (n + e >= size) break;
    memcpy(out + n, entry, e);
    n += e;
  }
  out[n == first ? start : n] = 0;
  return n != first;
}
