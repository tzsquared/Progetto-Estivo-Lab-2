#define _POSIX_C_SOURCE 200809L
#include "types.h"
#include "rescuers.h"
#include "log.h"
#include <ctype.h>

#define FILENAME "rescuers.conf"

rescuer_digital_twin_t *mezzi_totali = NULL;
int tot_mezzi = 0;

static char *trim(char *text)
{
    while (isspace((unsigned char)*text))
        text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return text;
}

static int parse_integer(const char *text, int minimum, int *value)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    while (isspace((unsigned char)*end))
        end++;
    if (errno || end == text || *end || parsed < minimum || parsed > INT_MAX)
        return -1;
    *value = (int)parsed;
    return 0;
}

int parse_rescuers(void)
{
    FILE *file = fopen(FILENAME, "r");
    if (!file)
    {
        perror(FILENAME);
        return -1;
    }
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    int result = 0;
    while ((length = getline(&line, &capacity, file)) != -1)
    {
        (void)length;
        char name[128], count_text[32], speed_text[32], x_text[32], y_text[32], extra;
        char *entry = trim(line);
        if (!*entry)
            continue;
        if (sscanf(entry, " [ %127[^]] ] [ %31[^]] ] [ %31[^]] ] [ %31[^;] ; %31[^]] ] %c",
                   name, count_text, speed_text, x_text, y_text, &extra) != 5)
        {
            fprintf(stderr, "%s: riga non valida: %s", FILENAME, entry);
            result = -1;
            break;
        }
        trim(name);
        int count, speed, x, y;
        if (!*name || parse_integer(count_text, 1, &count) || parse_integer(speed_text, 1, &speed) ||
            parse_integer(x_text, 0, &x) || parse_integer(y_text, 0, &y))
        {
            fprintf(stderr, "%s: valori non validi\n", FILENAME);
            result = -1;
            break;
        }
        if (count > MAX_EMERGENZE * 10 - tot_mezzi)
        {
            fprintf(stderr, "%s: numero di soccorritori eccessivo\n", FILENAME);
            result = -1;
            break;
        }
        rescuer_type_t *type = calloc(1, sizeof(*type));
        rescuer_digital_twin_t *expanded = realloc(mezzi_totali, (size_t)(tot_mezzi + count) * sizeof(*mezzi_totali));
        if (!type || !expanded)
        {
            free(type);
            fprintf(stderr, "Memoria insufficiente durante il parsing dei soccorritori\n");
            result = -1;
            break;
        }
        mezzi_totali = expanded;
        type->rescuer_type_name = strdup(name);
        if (!type->rescuer_type_name)
        {
            free(type);
            fprintf(stderr, "Memoria insufficiente durante il parsing dei soccorritori\n");
            result = -1;
            break;
        }
        type->speed = speed;
        type->x = x;
        type->y = y;
        for (int i = 0; i < count; i++)
        {
            mezzi_totali[tot_mezzi + i] = (rescuer_digital_twin_t){
                .id = 1001 + tot_mezzi + i, .x = x, .y = y, .rescuer = type, .status = IDLE};
        }
        tot_mezzi += count;
    }
    if (ferror(file))
    {
        perror("Lettura rescuers.conf");
        result = -1;
    }
    free(line);
    if (fclose(file) == EOF)
    {
        perror("Chiusura rescuers.conf");
        result = -1;
    }
    return result;
}

void free_rescuers(void)
{
    for (int i = 0; i < tot_mezzi; i++)
    {
        bool first = true;
        for (int j = 0; j < i; j++)
            if (mezzi_totali[j].rescuer == mezzi_totali[i].rescuer)
                first = false;
        if (first)
        {
            free(mezzi_totali[i].rescuer->rescuer_type_name);
            free(mezzi_totali[i].rescuer);
        }
    }
    free(mezzi_totali);
    mezzi_totali = NULL;
    tot_mezzi = 0;
}
