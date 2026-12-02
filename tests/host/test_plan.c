#include <string.h>

#include "check.h"
#include "plan.h"

static plan_t plan;
static db_t db;
static uint8_t probe_answer[PLAN_MAX_FILES];

static uint8_t probe(uint8_t type, const uint8_t *name, const uint8_t *sha256)
{
  (void)type;
  (void)sha256;
  return probe_answer[name[1] - 'A'];
}

static void add_file(uint8_t project, uint8_t index, uint8_t type, bool archived, uint32_t size, uint8_t sha)
{
  plan_file_t *f = &plan.files[plan.file_count++];
  memset(f, 0, sizeof(*f));
  f->project = project;
  f->type = type;
  f->name[0] = 'F';
  f->name[1] = (uint8_t)('A' + index);
  f->flags = archived ? FILE_ARCHIVED : 0;
  f->raw_size = size;
  memset(f->sha256, sha, SHA_SIZE);
}

static void setup(void)
{
  memset(&plan, 0, sizeof(plan));
  memset(&db, 0, sizeof(db));
  memset(probe_answer, PROBE_ABSENT, sizeof(probe_answer));
  strcpy(plan.root, "game");
  strcpy(plan.projects[0].slug, "lib");
  strcpy(plan.projects[1].slug, "game");
  plan.project_count = 2;
  add_file(0, 0, VAR_APPVAR, true, 4000, 1);
  add_file(1, 1, VAR_PROTECTED, true, 60000, 2);
  add_file(1, 2, VAR_APPVAR, false, 1000, 3);
}

static uint8_t lib_raw[] = {3, 0, 0xC0, 0xC1, 12}, app_header[] = {0x81, 0x0F, 0x00, 0x09, 0x48, 0x0B};
static bool present = true;

static uint32_t raw_probe(uint8_t type, const uint8_t *name, const uint8_t **raw)
{
  if (!present) return 0;
  if (type == VAR_APP) {
    *raw = app_header;
    return var_app_size(app_header);
  }
  *raw = lib_raw;
  return name[1] == 'A' ? sizeof(lib_raw) : 60000;
}

static void have(void)
{
  enum { PATH_SIZE = 600, BASE_LENGTH = 2 };
  char path[PATH_SIZE];
  setup();
  strcpy(plan.apps[0], "lwIP");
  plan.app_count = 1;
  plan.files[0].flags |= FILE_LIBLOAD;
  strcpy(path, "/x");
  CHECK(plan_have(&plan, path, sizeof(path), raw_probe));
  CHECK(!strcmp(path, "/x&have=6c774950.36.608533,4641.21.5.12"));

  plan.files[0].flags &= (uint8_t)~FILE_LIBLOAD;
  strcpy(path, "/x");
  CHECK(plan_have(&plan, path, sizeof(path), raw_probe) && !strcmp(path, "/x&have=6c774950.36.608533,4641.21.5"));
  plan.files[0].flags |= FILE_LIBLOAD;
  lib_raw[3] = 0;
  strcpy(path, "/x");
  CHECK(plan_have(&plan, path, sizeof(path), raw_probe) && !strcmp(path, "/x&have=6c774950.36.608533,4641.21.5"));
  lib_raw[3] = 0xC1;

  strcpy(path, "/x");
  CHECK(plan_have(&plan, path, strlen("/x&have=6c774950.36.608533") + 1, raw_probe));
  CHECK(!strcmp(path, "/x&have=6c774950.36.608533"));
  strcpy(path, "/x");
  CHECK(!plan_have(&plan, path, strlen("/x&have=6c774950.36.608533"), raw_probe) && !strcmp(path, "/x"));
  CHECK(!plan_have(&plan, path, BASE_LENGTH + 1, raw_probe) && !strcmp(path, "/x"));
  present = false;
  CHECK(!plan_have(&plan, path, sizeof(path), raw_probe) && !strcmp(path, "/x"));
  present = true;
  app_header[2] = 1;
  plan.file_count = 0;
  CHECK(!plan_have(&plan, path, sizeof(path), raw_probe) && !strcmp(path, "/x"));
  app_header[2] = 0;

  setup();
  plan.file_count = 0;
  static const uint8_t builtin[VAR_NAME_SIZE] = {0x5D, 0x00}, named[VAR_NAME_SIZE] = {0x5D, 'L', 'O', 'N', 'G', 'L'};
  for (uint8_t i = 0; i < PLAN_MAX_FILES; i++) {
    add_file(0, i, VAR_LIST, false, 11, 1);
    memcpy(plan.files[i].name, i % 2 ? builtin : named, VAR_NAME_SIZE);
  }
  CHECK(plan_have(&plan, path, sizeof(path), raw_probe));
  size_t n = strlen(path);
  CHECK(n < sizeof(path) && n + strlen(",5d4c4f4e474c.1.60000") >= sizeof(path));
  CHECK(!strncmp(path, "/x&have=5d4c4f4e474c.1.60000,5d00.1.60000,", 42));
  CHECK(!strcmp(path + n - strlen(".1.60000"), ".1.60000"));

  setup();
  plan.projects[0].flags = PROJECT_INSTALLED;
  plan.projects[2] = plan.projects[0];
  strcpy(plan.projects[2].slug, "dep");
  plan.project_count = 3;
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK && plan.projects[2].flags == PROJECT_INSTALLED);
  char slug[8];
  for (int i = 0; i < DB_MAX_PROJECTS - 2; i++) {
    sprintf(slug, "x%d", i + 10);
    db_add(&db, slug);
  }
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK);
}

static void ram_peak_counts_archived_files_before_ram_files(void)
{
  setup();
  plan.file_count = 0;
  add_file(0, 0, VAR_PROTECTED, false, 2643, 1);
  add_file(0, 1, VAR_APPVAR, true, 65202, 2);
  add_file(0, 2, VAR_APPVAR, true, 65202, 3);
  add_file(1, 3, VAR_PROTECTED, false, 39940, 4);
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK);
  CHECK(plan.ram_needed == PLAN_RAM_RESERVE + 2 * PLAN_VAR_OVERHEAD + 65202);
  plan.files[3].raw_size = 65000;
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK);
  CHECK(plan.ram_needed == PLAN_RAM_RESERVE + 4 * PLAN_VAR_OVERHEAD + 2643 + 65000);
}

void test_plan(void)
{
  ram_peak_counts_archived_files_before_ram_files();
  have();
  uint8_t sha[SHA_SIZE];
  setup();
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK);
  CHECK(plan.downloads == 3 && plan.download_bytes == 65000);
  CHECK(plan.ram_needed == PLAN_RAM_RESERVE + 2 * PLAN_VAR_OVERHEAD + 60000);
  CHECK(plan.archive_needed == 64000 + 2 * PLAN_VAR_OVERHEAD);

  setup();
  uint8_t g = db_add(&db, "game"), o = db_add(&db, "other");
  memset(sha, 2, SHA_SIZE);
  db_set_file(&db, g, VAR_PROGRAM, plan.files[1].name, sha);
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK);
  CHECK(plan.files[1].flags & FILE_SKIP && plan.files[1].flags & FILE_RECORDED && plan.downloads == 2);
  memset(sha, 9, SHA_SIZE);
  db_set_file(&db, g, VAR_PROGRAM, plan.files[1].name, sha);
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK && plan.files[1].flags & FILE_DOWNLOAD);

  db_set_file(&db, o, VAR_APPVAR, plan.files[2].name, sha);
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_OWNED);
  CHECK(!strcmp(plan.problem, "FC other"));

  setup();
  probe_answer[1] = PROBE_DIFFERENT;
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_EXISTS && !strcmp(plan.problem, "FB"));
  setup();
  probe_answer[0] = PROBE_DIFFERENT;
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK && plan.replace_asks == 1 && !strcmp(plan.problem, "FA"));
  CHECK(plan.files[0].flags & FILE_ASK && plan.files[0].flags & FILE_DOWNLOAD);
  CHECK(plan.projects[0].flags & PROJECT_PREEXISTING && plan.downloads == 3);
  setup();
  plan.adopting = true;
  probe_answer[0] = PROBE_DIFFERENT;
  probe_answer[1] = PROBE_SAME;
  probe_answer[2] = PROBE_DIFFERENT;
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK && plan.replace_asks == 2 && !strcmp(plan.problem, "FC"));
  CHECK(plan.files[1].flags & FILE_ADOPT && plan.files[2].flags & FILE_ASK && plan.downloads == 2);
  setup();
  plan.adopting = true;
  probe_answer[1] = PROBE_RESERVED;
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_EXISTS);
  setup();
  probe_answer[0] = PROBE_SELF;
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_EXISTS && !strcmp(plan.problem, "FA"));
  setup();
  probe_answer[1] = PROBE_RESERVED;
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_EXISTS);
  setup();
  probe_answer[1] = PROBE_SELF;
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_EXISTS);
  setup();
  strcpy(plan.projects[1].slug, "ceagle");
  probe_answer[1] = PROBE_SELF;
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK && plan.files[1].flags & FILE_DOWNLOAD);

  setup();
  probe_answer[0] = PROBE_SAME;
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK);
  CHECK(plan.files[0].flags & FILE_ADOPT && !(plan.files[0].flags & FILE_DOWNLOAD));
  CHECK(plan.projects[0].flags & PROJECT_PREEXISTING && plan.downloads == 2);
  setup();
  probe_answer[0] = PROBE_LIBRARY;
  CHECK(plan_check(&plan, &db, probe) == PLAN_OK && plan.replace_asks == 1 && plan.files[0].flags & FILE_ASK);

  setup();
  char slug[8];
  for (int i = 0; i < DB_MAX_PROJECTS - 1; i++) {
    sprintf(slug, "x%d", i + 10);
    db_add(&db, slug);
  }
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_DB_FULL);
  setup();
  db_add(&db, "lib");
  db_add(&db, "game");
  memset(sha, 7, SHA_SIZE);
  for (int i = 0; i < DB_MAX_FILES - 2; i++) {
    uint8_t n[VAR_NAME_SIZE] = {'Z', (uint8_t)('A' + i / 26), (uint8_t)('A' + i % 26)};
    db_set_file(&db, 0, VAR_APPVAR, n, sha);
  }
  CHECK(plan_check(&plan, &db, probe) == PLAN_E_DB_FULL);
}
