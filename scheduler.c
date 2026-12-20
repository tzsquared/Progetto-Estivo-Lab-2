#define _POSIX_C_SOURCE 200809L
#include "scheduler.h"
#include "rescuers.h"
#include <stdint.h>
#include "emergency.h"
#include "log.h"

emergency_t emergenze_valide[MAX_EMERGENZE];
int tot_emer_valide;

static thrd_t workers[MAX_EMERGENZE];
static int pending[MAX_EMERGENZE];
static int pending_count;
static int active_workers;
static bool stopping;
static thrd_t dispatcher;
static mtx_t scheduler_mutex;
static cnd_t scheduler_changed;
static mtx_t *resource_mutex;

static void log_emergency(int id, const char *message)
{
    char id_text[24];
    snprintf(id_text, sizeof(id_text), "%d", id);
    scrivi_log(id_text, "EMERGENCY_STATUS", message);
}

static int travel_time(const emergency_type_t *type, int x, int y)
{
    int max_time = 0;
    for (int r = 0; r < type->rescuers_req_number; r++)
    {
        rescuer_request_t *request = &type->rescuers[r];
        int assigned = 0;
        for (int i = 0; i < tot_mezzi && assigned < request->required_count; i++)
        {
            if (mezzi_totali[i].rescuer == request->type && mezzi_totali[i].status == IDLE)
            {
                int dx = abs(mezzi_totali[i].x - x);
                int dy = abs(mezzi_totali[i].y - y);
                int speed = request->type->speed;
                int time = (dx + dy + speed - 1) / speed;
                if (time > max_time)
                    max_time = time;
                assigned++;
            }
        }
        if (assigned < request->required_count)
            return -1;
    }
    return max_time;
}

static void set_rescuer_status(int *ids, int count, rescuers_status_t expected, rescuers_status_t next)
{
    for (int n = 0; n < count; n++)
        for (int i = 0; i < tot_mezzi; i++)
            if (mezzi_totali[i].id == ids[n] && mezzi_totali[i].status == expected)
            {
                mezzi_totali[i].status = next;
                char id_text[24], message[256];
                snprintf(id_text, sizeof(id_text), "%d", ids[n]);
                snprintf(message, sizeof(message), "%s: stato %d", mezzi_totali[i].rescuer->rescuer_type_name, next);
                scrivi_log(id_text, "RESCUER_STATUS", message);
                break;
            }
}

static void worker_finished(int id, bool retry)
{
    mtx_lock(&scheduler_mutex);
    active_workers--;
    if (retry && !stopping && pending_count < MAX_EMERGENZE)
        pending[pending_count++] = id;
    cnd_broadcast(&scheduler_changed);
    mtx_unlock(&scheduler_mutex);
}

static int worker(void *argument)
{
    int id = (int)(intptr_t)argument;
    emergency_t *emergency = &emergenze_valide[id];
    emergency_type_t *type = &emergency->type;
    int ids[tot_mezzi];
    int count = 0;
    int arrival;
    int management = 0;

    mtx_lock(resource_mutex);
    arrival = travel_time(type, emergency->x, emergency->y);
    if (arrival < 0)
    {
        emergency->status = WAITING;
        mtx_unlock(resource_mutex);
        worker_finished(id, true);
        return 0;
    }
    for (int r = 0; r < type->rescuers_req_number; r++)
    {
        rescuer_request_t *request = &type->rescuers[r];
        int assigned = 0;
        for (int i = 0; i < tot_mezzi && assigned < request->required_count; i++)
            if (mezzi_totali[i].rescuer == request->type && mezzi_totali[i].status == IDLE)
            {
                ids[count++] = mezzi_totali[i].id;
                mezzi_totali[i].status = EN_ROUTE_TO_SCENE;
                assigned++;
            }
        if (request->time_to_manage > management)
            management = request->time_to_manage;
    }
    emergency->status = IN_PROGRESS;
    mtx_unlock(resource_mutex);

    char message[256];
    snprintf(message, sizeof(message), "%s: soccorritori assegnati, arrivo stimato %d s", type->emergency_desc, arrival);
    log_emergency(id, message);
    for (int i = 0; i < count; i++)
    {
        char rescuer_id[24];
        snprintf(rescuer_id, sizeof(rescuer_id), "%d", ids[i]);
        scrivi_log(rescuer_id, "RESCUER_STATUS", "In viaggio verso l'emergenza");
    }

    sleep((unsigned int)arrival);
    mtx_lock(resource_mutex);
    set_rescuer_status(ids, count, EN_ROUTE_TO_SCENE, ON_SCENE);
    mtx_unlock(resource_mutex);
    sleep((unsigned int)management);
    mtx_lock(resource_mutex);
    set_rescuer_status(ids, count, ON_SCENE, RETURNING_TO_BASE);
    mtx_unlock(resource_mutex);
    sleep((unsigned int)arrival);
    mtx_lock(resource_mutex);
    set_rescuer_status(ids, count, RETURNING_TO_BASE, IDLE);
    emergency->status = COMPLETED;
    snprintf(message, sizeof(message), "%s: COMPLETATA", type->emergency_desc);
    log_emergency(id, message);
    mtx_unlock(resource_mutex);
    worker_finished(id, false);
    return 0;
}

static int dispatch(void *unused)
{
    (void)unused;
    mtx_lock(&scheduler_mutex);
    while (true)
    {
        int selected = -1;
        int selected_priority = -1;
        for (int p = 0; p < pending_count; p++)
        {
            int id = pending[p];
            mtx_lock(resource_mutex);
            int estimate = travel_time(&emergenze_valide[id].type, emergenze_valide[id].x, emergenze_valide[id].y);
            mtx_unlock(resource_mutex);
            short priority = emergenze_valide[id].type.priority;
            int timeout = priority == 1 ? PRIORITY_1 : priority == 2 ? PRIORITY_2 : 0;
            time_t elapsed = time(NULL) - emergenze_valide[id].time;
            if (timeout && (elapsed >= timeout || (estimate >= 0 && elapsed + estimate > timeout)))
            {
                emergenze_valide[id].status = TIMEOUT;
                char message[256];
                snprintf(message, sizeof(message), "%s: TIMEOUT", emergenze_valide[id].type.emergency_desc);
                log_emergency(id, message);
                memmove(&pending[p], &pending[p + 1], (size_t)(pending_count - p - 1) * sizeof(pending[0]));
                pending_count--;
                p--;
                continue;
            }
            if (estimate >= 0 && (selected < 0 || priority > selected_priority ||
                                  (priority == selected_priority && emergenze_valide[id].time < emergenze_valide[selected].time)))
            {
                selected = id;
                selected_priority = priority;
            }
        }
        if (stopping && pending_count == 0 && active_workers == 0)
            break;
        if (selected >= 0)
        {
            int at = 0;
            while (pending[at] != selected)
                at++;
            memmove(&pending[at], &pending[at + 1], (size_t)(pending_count - at - 1) * sizeof(pending[0]));
            pending_count--;
            active_workers++;
            if (thrd_create(&workers[selected], worker, (void *)(intptr_t)selected) != thrd_success)
            {
                active_workers--;
                emergenze_valide[selected].status = WAITING;
                pending[pending_count++] = selected;
                struct timespec retry;
                timespec_get(&retry, TIME_UTC);
                retry.tv_sec++;
                cnd_timedwait(&scheduler_changed, &scheduler_mutex, &retry);
                continue;
            }
            thrd_detach(workers[selected]);
        }
        else
        {
            if (stopping && pending_count == 0 && active_workers == 0)
                break;
            struct timespec wake;
            timespec_get(&wake, TIME_UTC);
            wake.tv_sec++;
            cnd_timedwait(&scheduler_changed, &scheduler_mutex, &wake);
        }
    }
    mtx_unlock(&scheduler_mutex);
    return 0;
}

int scheduler_init(void)
{
    static mtx_t resources;
    resource_mutex = &resources;
    if (mtx_init(resource_mutex, mtx_plain) != thrd_success ||
        mtx_init(&scheduler_mutex, mtx_plain) != thrd_success ||
        cnd_init(&scheduler_changed) != thrd_success)
        return -1;
    if (thrd_create(&dispatcher, dispatch, NULL) != thrd_success)
        return -1;
    return 0;
}

int scheduler_add(int emer_id)
{
    mtx_lock(&scheduler_mutex);
    if (pending_count >= MAX_EMERGENZE || stopping)
    {
        mtx_unlock(&scheduler_mutex);
        return -1;
    }
    pending[pending_count++] = emer_id;
    cnd_signal(&scheduler_changed);
    mtx_unlock(&scheduler_mutex);
    return 0;
}

void scheduler_shutdown(void)
{
    mtx_lock(&scheduler_mutex);
    stopping = true;
    cnd_broadcast(&scheduler_changed);
    mtx_unlock(&scheduler_mutex);
    thrd_join(dispatcher, NULL);
    cnd_destroy(&scheduler_changed);
    mtx_destroy(&scheduler_mutex);
    mtx_destroy(resource_mutex);
}
