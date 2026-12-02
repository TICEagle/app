#ifndef CEAGLE_PLAN_H
#define CEAGLE_PLAN_H

#include "api.h"
#include "db.h"

#define PLAN_VAR_OVERHEAD 32u
#define PLAN_RAM_RESERVE 4096u
#define PLAN_PASSES 2

enum { PROBE_ABSENT, PROBE_SAME, PROBE_DIFFERENT, PROBE_LIBRARY, PROBE_RESERVED, PROBE_SELF };

typedef uint8_t (*var_probe_t)(uint8_t type, const uint8_t *name, const uint8_t *sha256);
typedef uint32_t (*raw_probe_t)(uint8_t type, const uint8_t *name, const uint8_t **raw);

bool plan_in_pass(const plan_file_t *f, uint8_t project, uint8_t pass);
uint8_t plan_check(plan_t *plan, db_t *db, var_probe_t probe);
bool plan_have(const plan_t *plan, char *out, size_t size, raw_probe_t probe);

#endif
