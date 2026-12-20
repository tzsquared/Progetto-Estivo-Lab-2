#define _POSIX_C_SOURCE 200809L
#include "types.h"
#include "env.h"
#include "rescuers.h"
#include "emergency.h"
#include "scheduler.h"
#include "log.h"
#include <assert.h>

int parse_rescuers(void);
int parse_emergency_types(void);

int main(void)
{
    assert(crea_log("tests.log") == 0);
    assert(parse_env(0) == 0);
    assert(strcmp(n_queue, "/emergenze671860") == 0);
    assert(width == 800 && height == 500);
    assert(parse_rescuers() == 0);
    assert(tot_mezzi == 15);
    assert(parse_emergency_types() == 0);
    assert(tot_emergenze == 3);
    assert(scheduler_init() == 0);

    emergenze_valide[0] = (emergency_t){
        .type = emergenze_totali[0], .status = WAITING, .x = 200, .y = 100, .time = time(NULL)};
    tot_emer_valide = 1;
    assert(scheduler_add(0) == 0);
    scheduler_shutdown();
    assert(emergenze_valide[0].status == COMPLETED);

    free_emergenze();
    free_rescuers();
    chiudi_log();
    remove("tests.log");
    puts("Test superati.");
    return 0;
}
