#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

#include "input.h"

#define MAX_LINE_LENGTH 1024

static int parse_integer(const char *token, int *value)
{
    char *end;
    errno = 0;

    long parsed = strtol(token, &end, 10);

    if (errno != 0 || end == token || *end != '\0' ||
        parsed < INT_MIN || parsed > INT_MAX) {
        return 0;
    }

    *value = (int)parsed;
    return 1;
}

int load_processes(const char *filename,
                  Process processes[],
                  int *count,
                  int max_processes)
{
    if (filename == NULL || processes == NULL ||
        count == NULL || max_processes <= 0) {
        fprintf(stderr, "Invalid input parameters.\n");
        return 0;
    }

    FILE *file = fopen(filename, "r");

    if (file == NULL) {
        fprintf(stderr, "Error: Cannot open workload file: %s\n",
                filename);
        return 0;
    }

    *count = 0;

    char line[MAX_LINE_LENGTH];
    int line_number = 0;

    while (fgets(line, sizeof(line), file) != NULL) {

        line_number++;
        if (strlen(line) == sizeof(line) - 1 &&
            line[sizeof(line)-2] != '\n' && fgetc(file) != EOF) {
            fprintf(stderr, "Error on line %d: Line too long.\n", line_number);
            fclose(file);
            return 0;
        }

        /* Skip empty lines and comments. */
        char *ptr = line;

        while (*ptr == ' ' || *ptr == '\t' || *ptr == '\n' || *ptr == '\r')
            ptr++;

        if (*ptr == '\0' || *ptr == '#')
            continue;

        /* Tokenize the line. */
        char *tokens[3 + MAX_BURSTS + 1];
        int token_count = 0;

        char *token = strtok(line, " \t\r\n");

        while (token != NULL) {

            if (token[0] == '#')
                break;

            if (token_count >= 3 + MAX_BURSTS) {
                fprintf(stderr,
                        "Error on line %d: Too many values.\n",
                        line_number);
                fclose(file);
                return 0;
            }

            tokens[token_count++] = token;
            token = strtok(NULL, " \t\r\n");
        }

        /* PID, arrival, priority and at least one CPU burst. */
        if (token_count < 4) {
            fprintf(stderr,
                    "Error on line %d: Invalid process format.\n",
                    line_number);
            fclose(file);
            return 0;
        }

        int pid;
        int arrival;
        int priority;

        const char *pid_text = tokens[0];
        int pid_prefixed = pid_text[0] == 'P';
        if (pid_prefixed) pid_text++;
        if (!parse_integer(pid_text, &pid) ||
            !parse_integer(tokens[1], &arrival) ||
            !parse_integer(tokens[2], &priority)) {

            fprintf(stderr,
                    "Error on line %d: Invalid numeric value.\n",
                    line_number);
            fclose(file);
            return 0;
        }

        if (pid <= 0 || arrival < 0 || priority < 0) {
            fprintf(stderr,
                    "Error on line %d: PID must be positive, "
                    "arrival and priority must be non-negative.\n",
                    line_number);
            fclose(file);
            return 0;
        }

        /* Burst count must be odd: CPU, IO, CPU, ... CPU. */
        int burst_count = token_count - 3;

        if (burst_count > MAX_BURSTS || burst_count % 2 == 0) {
            fprintf(stderr,
                    "Error on line %d: Invalid CPU/I/O burst sequence.\n",
                    line_number);
            fclose(file);
            return 0;
        }

        if (*count >= max_processes) {
            fprintf(stderr,
                    "Error on line %d: Maximum process count exceeded.\n",
                    line_number);
            fclose(file);
            return 0;
        }

        /* Check duplicate PID. */
        for (int i = 0; i < *count; i++) {
            if (processes[i].pid == pid) {
                fprintf(stderr,
                        "Error on line %d: Duplicate PID %d.\n",
                        line_number, pid);
                fclose(file);
                return 0;
            }
        }

        Process p = {0};

        p.pid = pid;
        p.pid_prefixed = pid_prefixed;
        p.state = NEW;
        p.priority = priority;
        p.original_priority = priority;
        p.arrival_time = arrival;
        p.first_dispatch = 0;
        p.burst_count = burst_count;
        p.current_burst_index = 0;
        p.remaining_time = 0;
        p.waiting_time = 0;
        p.ready_since = arrival;

        for (int i = 0; i < burst_count; i++) {

            int burst;

            if (!parse_integer(tokens[i + 3], &burst) ||
                burst <= 0) {

                fprintf(stderr,
                        "Error on line %d: Burst values must be "
                        "positive integers.\n",
                        line_number);
                fclose(file);
                return 0;
            }

            p.bursts[i] = burst;
        }

        /* Initial remaining time is the first CPU burst. */
        p.remaining_time = p.bursts[0];

        processes[*count] = p;
        (*count)++;
    }

    if (ferror(file)) {
        fprintf(stderr, "Error while reading workload file.\n");
        fclose(file);
        return 0;
    }

    fclose(file);

    if (*count == 0) {
        fprintf(stderr, "Error: Workload file contains no processes.\n");
        return 0;
    }

    return 1;
}
