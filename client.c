#include "types.h"
#include "env.h"
#include "queue.h"

#define MSG_STOP "fileEnd"

static int parse_nonnegative(const char *text, long *value)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (errno || end == text || *end != '\0' || parsed < 0)
        return -1;
    *value = parsed;
    return 0;
}

static int send_request(const char *name, const char *x_text, const char *y_text, const char *delay_text)
{
    long x, y, delay;
    if (parse_nonnegative(x_text, &x) || parse_nonnegative(y_text, &y) || parse_nonnegative(delay_text, &delay) ||
        x > INT_MAX || y > INT_MAX || delay > UINT_MAX)
    {
        fprintf(stderr, "Coordinate e ritardo devono essere interi non negativi validi.\n");
        return -1;
    }
    if (delay)
        sleep((unsigned int)delay);

    char message[MAX_SIZE];
    int length = snprintf(message, sizeof(message), "%s %ld %ld %ld", name, x, y, delay);
    if (length < 0 || (size_t)length >= sizeof(message))
    {
        fprintf(stderr, "Richiesta troppo lunga.\n");
        return -1;
    }
    message_queue_t queue;
    if (queue_client_open(&queue, n_queue) == -1)
    {
        perror("Apertura coda");
        return -1;
    }
    int result = queue_send(queue, n_queue, message, (size_t)length + 1) == -1 ? -1 : 0;
    if (result == -1)
        perror("Invio richiesta");
    if (queue_close(queue) == -1)
    {
        perror("Chiusura coda");
        result = -1;
    }
    return result;
}

static int send_file(const char *filename)
{
    FILE *file = fopen(filename, "r");
    if (!file)
    {
        perror(filename);
        return -1;
    }
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    int result = 0;
    unsigned int line_number = 0;
    while ((length = getline(&line, &capacity, file)) != -1)
    {
        (void)length;
        line_number++;
        char name[EMERGENCY_NAME_LENGTH], x[32], y[32], delay[32], extra;
        if (sscanf(line, " %63s %31s %31s %31s %c", name, x, y, delay, &extra) != 4)
        {
            fprintf(stderr, "%s:%u: formato atteso: nome x y delay\n", filename, line_number);
            result = -1;
            break;
        }
        if (send_request(name, x, y, delay) == -1)
        {
            fprintf(stderr, "%s:%u: invio non riuscito\n", filename, line_number);
            result = -1;
            break;
        }
    }
    if (ferror(file))
    {
        perror("Lettura file");
        result = -1;
    }
    free(line);
    if (fclose(file) == EOF)
    {
        perror("Chiusura file");
        result = -1;
    }
    return result;
}

int main(int argc, char *argv[])
{
    if (parse_env(0) != 0)
        return EXIT_FAILURE;
    if (argc == 5)
        return send_request(argv[1], argv[2], argv[3], argv[4]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 3 && strcmp(argv[1], "-f") == 0)
        return send_file(argv[2]) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 2 && strcmp(argv[1], "exit") == 0)
    {
        message_queue_t queue;
        if (queue_client_open(&queue, n_queue) == -1)
        {
            perror("Apertura coda");
            return EXIT_FAILURE;
        }
        int result = queue_send(queue, n_queue, MSG_STOP, sizeof(MSG_STOP)) == -1 ? -1 : 0;
        if (result == -1)
            perror("Invio arresto");
        if (queue_close(queue) == -1)
        {
            perror("Chiusura coda");
            result = -1;
        }
        return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    fprintf(stderr,
            "Uso:\n"
            "  %s <emergenza> <x> <y> <delay-secondi>\n"
            "  %s -f <file>\n"
            "  %s exit\n", argv[0], argv[0], argv[0]);
    return EXIT_FAILURE;
}
