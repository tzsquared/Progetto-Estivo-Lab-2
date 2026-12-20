#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"

extern emergency_t emergenze_valide[MAX_EMERGENZE];
extern int tot_emer_valide;

int scheduler_init(void);
int scheduler_add(int emer_id);
void scheduler_shutdown(void);

#endif
