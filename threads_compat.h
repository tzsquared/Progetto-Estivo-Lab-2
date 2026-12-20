#ifndef THREADS_COMPAT_H
#define THREADS_COMPAT_H

#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

typedef pthread_t thrd_t;
typedef pthread_mutex_t mtx_t;
typedef pthread_cond_t cnd_t;
typedef int (*thrd_start_t)(void *);
#define thrd_success 0
#define mtx_plain 0
#define mtx_timed 1

static inline int mtx_init(mtx_t *mutex, int type)
{
    (void)type;
    return pthread_mutex_init(mutex, NULL);
}
static inline int mtx_lock(mtx_t *mutex) { return pthread_mutex_lock(mutex); }
static inline int mtx_unlock(mtx_t *mutex) { return pthread_mutex_unlock(mutex); }
static inline int mtx_destroy(mtx_t *mutex) { return pthread_mutex_destroy(mutex); }
static inline int cnd_init(cnd_t *condition) { return pthread_cond_init(condition, NULL); }
static inline int cnd_signal(cnd_t *condition) { return pthread_cond_signal(condition); }
static inline int cnd_broadcast(cnd_t *condition) { return pthread_cond_broadcast(condition); }
static inline int cnd_wait(cnd_t *condition, mtx_t *mutex) { return pthread_cond_wait(condition, mutex); }
static inline int cnd_timedwait(cnd_t *condition, mtx_t *mutex, const struct timespec *time)
{
    return pthread_cond_timedwait(condition, mutex, time);
}
static inline int cnd_destroy(cnd_t *condition) { return pthread_cond_destroy(condition); }

typedef struct {
    thrd_start_t function;
    void *argument;
} thrd_start_data_t;
static inline void *thrd_start_adapter(void *data)
{
    thrd_start_data_t *start = data;
    thrd_start_t function = start->function;
    void *argument = start->argument;
    free(start);
    return (void *)(intptr_t)function(argument);
}
static inline int thrd_create(thrd_t *thread, thrd_start_t function, void *argument)
{
    thrd_start_data_t *start = malloc(sizeof(*start));
    if (!start)
        return -1;
    *start = (thrd_start_data_t){function, argument};
    int result = pthread_create(thread, NULL, thrd_start_adapter, start);
    if (result != 0)
        free(start);
    return result == 0 ? thrd_success : result;
}
static inline int thrd_join(thrd_t thread, int *result)
{
    void *value;
    int status = pthread_join(thread, &value);
    if (result)
        *result = (int)(intptr_t)value;
    return status == 0 ? thrd_success : status;
}
static inline int thrd_detach(thrd_t thread) { return pthread_detach(thread) == 0 ? thrd_success : -1; }

#endif
