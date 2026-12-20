/*
 * Input (lines starting with # are comments, numbers separated by spaces):
 *   bank:   n m, Total (m), Max (n x m), Allocation (n x m),
 *           then requests "REQ T1 1 0 2"
 *   detect: n m, Available (m), Allocation (n x m), Request (n x m)
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "deadlock.h"

#define MAXN 32
#define MAXM 16
#define MAXV 1000000

typedef int Matrix[MAXN][MAXM];

/* Reads the next word, skipping comment lines. */
static int next_word(FILE *f, char *word)
{
    static int line_start = 1;
    int c = fgetc(f);
    int len = 0;

    while (c != EOF && (isspace(c) || (c == '#' && line_start))) {
        if (c == '#')
            while (c != EOF && c != '\n')
                c = fgetc(f);
        if (c == '\n')
            line_start = 1;
        c = fgetc(f);
    }
    int too_long = 0;
    while (c != EOF && !isspace((unsigned char)c)) {
        if (len < 31)
            word[len++] = (char)c;
        else
            too_long = 1;
        c = fgetc(f);
    }
    if (too_long) {
        word[0] = '!';
        len = 1;
    }
    word[len] = '\0';
    line_start = (c == '\n');
    return len > 0;
}

static int parse_int(const char *text, int *out)
{
    char *end;
    long v = strtol(text, &end, 10);

    if (end == text || *end != '\0' || v < 0 || v > MAXV)
        return 0;
    *out = (int)v;
    return 1;
}

static int read_int(FILE *f, int *out)
{
    char word[32];

    return next_word(f, word) && parse_int(word, out);
}

static int read_row(FILE *f, int *row, int m)
{
    for (int j = 0; j < m; j++)
        if (!read_int(f, &row[j]))
            return 0;
    return 1;
}

static int read_matrix(FILE *f, Matrix a, int n, int m)
{
    for (int i = 0; i < n; i++)
        if (!read_row(f, a[i], m))
            return 0;
    return 1;
}

static void print_row(const char *label, const int *row, int m)
{
    printf("%s:", label);
    for (int j = 0; j < m; j++)
        printf(" %d", row[j]);
    printf("\n");
}

static int fits(const int *need, const int *work, int m)
{
    for (int j = 0; j < m; j++)
        if (need[j] > work[j])
            return 0;
    return 1;
}

/* Safety algorithm: returns 1 and fills seq if the state is safe. */
static int safe(int n, int m, const int *avail, Matrix alloc, Matrix need,
                int *seq)
{
    int work[MAXM], done[MAXN] = {0};

    memcpy(work, avail, sizeof(int) * (size_t)m);
    for (int k = 0; k < n; k++) {
        int i = 0;
        /* lowest numbered unfinished process with Need <= Work */
        while (i < n && (done[i] || !fits(need[i], work, m)))
            i++;
        if (i == n)
            return 0;
        for (int j = 0; j < m; j++)
            work[j] += alloc[i][j];
        done[i] = 1;
        seq[k] = i;
    }
    return 1;
}

static int bank(FILE *f, int n, int m)
{
    static Matrix max, alloc, need;
    int total[MAXM], avail[MAXM], seq[MAXN];
    char word[32];

    if (!read_row(f, total, m) || !read_matrix(f, max, n, m) ||
        !read_matrix(f, alloc, n, m))
        return 0;

    for (int j = 0; j < m; j++) {
        long used = 0;
        for (int i = 0; i < n; i++) {
            if (alloc[i][j] > max[i][j])
                return 0;
            need[i][j] = max[i][j] - alloc[i][j];
            used += alloc[i][j];
        }
        if (used > total[j])
            return 0;
        avail[j] = total[j] - (int)used;
    }

    print_row("Available", avail, m);
    printf("Need:\n");
    for (int i = 0; i < n; i++) {
        char label[16];
        snprintf(label, sizeof label, "T%d", i);
        print_row(label, need[i], m);
    }
    if (safe(n, m, avail, alloc, need, seq)) {
        printf("Safe sequence:");
        for (int i = 0; i < n; i++)
            printf(" T%d", seq[i]);
        printf("\n");
    } else {
        printf("UNSAFE\n");
    }

    while (next_word(f, word)) {
        int p, req[MAXM];

        if (strcmp(word, "REQ") != 0 || !next_word(f, word) ||
            word[0] != 'T' || !parse_int(word + 1, &p) || p >= n ||
            !read_row(f, req, m))
            return 0;

        printf("REQ T%d", p);
        for (int j = 0; j < m; j++)
            printf(" %d", req[j]);
        printf(" -> ");

        if (!fits(req, need[p], m)) {
            printf("DENIED: exceeds need\n");
        } else if (!fits(req, avail, m)) {
            printf("WAIT: resources not available\n");
        } else {
            /* grant tentatively, undo if the result is unsafe */
            for (int j = 0; j < m; j++) {
                avail[j] -= req[j];
                alloc[p][j] += req[j];
                need[p][j] -= req[j];
            }
            if (safe(n, m, avail, alloc, need, seq)) {
                printf("GRANTED\n");
            } else {
                for (int j = 0; j < m; j++) {
                    avail[j] += req[j];
                    alloc[p][j] -= req[j];
                    need[p][j] += req[j];
                }
                printf("DENIED: unsafe state\n");
            }
        }
    }
    return 1;
}

/* Marks the deadlocked processes and returns how many there are. */
static int find_deadlock(int n, int m, const int *avail, Matrix alloc,
                         Matrix req, const int *dead, int *stuck)
{
    int work[MAXM], done[MAXN], count = 0, changed = 1;

    memcpy(work, avail, sizeof(int) * (size_t)m);
    for (int i = 0; i < n; i++) {
        /* a process holding nothing cannot be part of a deadlock */
        done[i] = 1;
        for (int j = 0; j < m; j++)
            if (!dead[i] && alloc[i][j] > 0)
                done[i] = 0;
    }
    while (changed) {
        changed = 0;
        for (int i = 0; i < n; i++) {
            if (!done[i] && fits(req[i], work, m)) {
                for (int j = 0; j < m; j++)
                    work[j] += alloc[i][j];
                done[i] = changed = 1;
                printf("  T%d can finish\n", i);
            }
        }
    }
    for (int i = 0; i < n; i++) {
        stuck[i] = !done[i];
        count += stuck[i];
    }
    return count;
}

static int detect(FILE *f, int n, int m)
{
    static Matrix alloc, req;
    int avail[MAXM], dead[MAXN] = {0}, stuck[MAXN];
    char word[32];

    if (!read_row(f, avail, m) || !read_matrix(f, alloc, n, m) ||
        !read_matrix(f, req, n, m) || next_word(f, word))
        return 0;

    while (find_deadlock(n, m, avail, alloc, req, dead, stuck)) {
        int victim = -1;
        long fewest = 0;

        printf("Deadlocked:");
        for (int i = 0; i < n; i++) {
            if (!stuck[i])
                continue;
            printf(" T%d", i);
            long held = 0;
            for (int j = 0; j < m; j++)
                held += alloc[i][j];
            /* "<=" makes the higher pid win a tie */
            if (victim < 0 || held <= fewest) {
                victim = i;
                fewest = held;
            }
        }
        printf("\nTerminate T%d\n", victim);
        for (int j = 0; j < m; j++) {
            avail[j] += alloc[victim][j];
            alloc[victim][j] = req[victim][j] = 0;
        }
        dead[victim] = 1;
        print_row("Available", avail, m);
    }
    printf("NO DEADLOCK\n");
    return 1;
}

int deadlock_command(int argc, char *argv[])
{
    if (argc != 3 ||
        (strcmp(argv[1], "bank") != 0 && strcmp(argv[1], "detect") != 0)) {
        fprintf(stderr, "Error: usage: minios deadlock bank|detect FILE\n");
        return 1;
    }

    FILE *f = fopen(argv[2], "r");
    if (!f) {
        fprintf(stderr, "Error: cannot open %s\n", argv[2]);
        return 1;
    }

    int n, m;
    int ok = read_int(f, &n) && read_int(f, &m) &&
             n >= 1 && n <= MAXN && m >= 1 && m <= MAXM;
    if (ok)
        ok = strcmp(argv[1], "bank") == 0 ? bank(f, n, m) : detect(f, n, m);
    fclose(f);

    if (!ok) {
        fprintf(stderr, "Error: malformed input file\n");
        return 1;
    }
    return 0;
}
