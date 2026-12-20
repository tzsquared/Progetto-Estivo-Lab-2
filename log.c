#include "types.h"
#include "macro.h"
int fd_log;
mtx_t log_mutex;

int crea_log(const char *filename)
{
    fd_log = open(filename, O_WRONLY | O_APPEND | O_CREAT, 0644);
    if (fd_log == -1)
    {
        perror("Apertura file di log");
        return -1;
    }
    if (mtx_init(&log_mutex, mtx_plain) != thrd_success)
    {
        close(fd_log);
        return -1;
    }
    return 0;
}

void scrivi_log(const char *id, const char *event, const char *message)
{
    char buffer[1024];
    time_t now = time(NULL);
    int riga = snprintf(buffer, sizeof(buffer), "[%ld] [%s] [%s] %s\n", now, id, event, message);

    if (riga < 0 || (size_t)riga >= sizeof(buffer))
        return;
    mtx_lock(&log_mutex);
    size_t written = 0;
    while (written < (size_t)riga)
    {
        ssize_t result = write(fd_log, buffer + written, (size_t)riga - written);
        if (result < 0 && errno == EINTR)
            continue;
        if (result <= 0)
        {
            mtx_unlock(&log_mutex);
            return;
        }
        written += (size_t)result;
    }
    mtx_unlock(&log_mutex);
}

void chiudi_log(void)
{
    int risultato;
    SCALL(risultato, close(fd_log), "⚠️ Errore durante la chiusura ⚠️");
    mtx_destroy(&log_mutex);
}