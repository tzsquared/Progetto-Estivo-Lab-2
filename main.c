#define _POSIX_C_SOURCE 200809L
#include "types.h"
#include "rescuers.h"
#include "emergency.h"
#include "env.h"
#include "log.h"
#include "queue.h"
#include "scheduler.h"

int parse_rescuers(void);
int parse_emergency_types(void);

static int parse_request(char *message, emergency_request_t *request)
{
    char name[EMERGENCY_NAME_LENGTH], x_text[32], y_text[32], delay_text[32], extra;
    if (sscanf(message, " %63s %31s %31s %31s %c", name, x_text, y_text, delay_text, &extra) != 4)
        return -1;
    char *end;
    errno = 0;
    long x = strtol(x_text, &end, 10);
    if (errno || end == x_text || *end || x < 0 || x >= width)
        return -1;
    errno = 0;
    long y = strtol(y_text, &end, 10);
    if (errno || end == y_text || *end || y < 0 || y >= height)
        return -1;
    errno = 0;
    long delay = strtol(delay_text, &end, 10);
    if (errno || end == delay_text || *end || delay < 0)
        return -1;
    strcpy(request->emergency_name, name);
    request->x = (int)x;
    request->y = (int)y;
    request->timestamp = time(NULL);
    return 0;
}

static int find_emergency(const char *name)
{
    for (int i = 0; i < tot_emergenze; i++)
        if (strcmp(name, emergenze_totali[i].emergency_desc) == 0)
            return i;
    return -1;
}

static void reject(int id, const char *reason)
{
    char id_text[24], message[256];
    snprintf(id_text, sizeof(id_text), "%d", id);
    snprintf(message, sizeof(message), "Emergenza rifiutata: %s", reason);
    scrivi_log(id_text, "MESSAGE_QUEUE", message);
}

int main(void)
{
    crea_log(LOG_FILE);
    if (parse_env(1) != 0 || parse_rescuers() != 0 || parse_emergency_types() != 0)
    {
        free_emergenze();
        free_rescuers();
        chiudi_log();
        return EXIT_FAILURE;
    }

    message_queue_t queue;
    if (queue_server_open(&queue, n_queue) == -1)
    {
        perror("Creazione coda messaggi");
        free_emergenze();
        free_rescuers();
        chiudi_log();
        return EXIT_FAILURE;
    }
    if (scheduler_init() != 0)
    {
        fprintf(stderr, "Inizializzazione scheduler non riuscita\n");
        queue_close(queue);
        queue_unlink(n_queue);
        free_emergenze();
        free_rescuers();
        chiudi_log();
        return EXIT_FAILURE;
    }

    scrivi_log("main", "MESSAGE_QUEUE", "Server avviato; attesa richieste");
    char buffer[MAX_SIZE];
    int request_id = 0;
    bool stopping = false;
    while (!stopping)
    {
        ssize_t bytes = queue_receive(queue, buffer, sizeof(buffer) - 1);
        if (bytes == -1)
        {
            if (errno == EINTR)
                continue;
            perror("Ricezione richiesta");
            break;
        }
        buffer[bytes] = '\0';
        if (strcmp(buffer, "fileEnd") == 0)
        {
            stopping = true;
            continue;
        }
        int id = request_id++;
        emergency_request_t request;
        if (parse_request(buffer, &request) != 0)
        {
            reject(id, "formato, coordinate o valori numerici non validi");
            continue;
        }
        int type_index = find_emergency(request.emergency_name);
        if (type_index < 0)
        {
            reject(id, "tipo non configurato");
            continue;
        }
        if (tot_emer_valide >= MAX_EMERGENZE)
        {
            reject(id, "raggiunto il limite di emergenze");
            continue;
        }
        emergency_t *emergency = &emergenze_valide[tot_emer_valide];
        *emergency = (emergency_t){
            .type = emergenze_totali[type_index],
            .status = WAITING,
            .x = request.x,
            .y = request.y,
            .time = request.timestamp,
            .rescuer_count = 0,
            .rescuers_dt = NULL};
        if (scheduler_add(tot_emer_valide) != 0)
        {
            reject(id, "coda di attesa piena");
            continue;
        }
        tot_emer_valide++;
        char message[256];
        snprintf(message, sizeof(message), "Emergenza accettata: %s [%d,%d]", request.emergency_name, request.x, request.y);
        char id_text[24];
        snprintf(id_text, sizeof(id_text), "%d", id);
        scrivi_log(id_text, "MESSAGE_QUEUE", message);
    }

    scrivi_log("main", "MESSAGE_QUEUE", "Arresto richiesto; completo le emergenze accettate");
    scheduler_shutdown();
    queue_close(queue);
    queue_unlink(n_queue);
    free_emergenze();
    free_rescuers();
    chiudi_log();
    return EXIT_SUCCESS;
}
