#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <inttypes.h>
#include "mem.h"

#define MAX_REFERENCES 100000
#define MAX_FRAMES 10000

static int error(const char *message)
{
    fprintf(stderr, "Error: %s\n", message);
    return 1;
}

static int positive(const char *s, int *out)
{
    char *end;
    errno = 0;
    long n = strtol(s, &end, 10);
    if (errno || end == s || *end || n <= 0 || n > INT_MAX)
        return 0;
    *out = (int)n;
    return 1;
}

typedef struct Block {
    int start;
    int size;
    int pid; /* 0 means free */
    struct Block *next;
} Block;

static Block *make_block(int start, int size, int pid, Block *next)
{
    Block *b = malloc(sizeof(*b));
    if (b)
        *b = (Block){start, size, pid, next};
    return b;
}

static void destroy_map(Block *head)
{
    while (head) {
        Block *next = head->next;
        free(head);
        head = next;
    }
}

static void print_map(Block *b)
{
    for (; b; b = b->next) {
        printf("[%d-%d ", b->start, b->start + b->size - 1);
        if (b->pid)
            printf("P%d]", b->pid);
        else
            printf("FREE]");
    }
    putchar('\n');
}

static void merge_free(Block *b)
{
    while (b && b->next) {
        if (!b->pid && !b->next->pid) {
            Block *next = b->next;
            b->size += next->size;
            b->next = next->next;
            free(next);
        } else {
            b = b->next;
        }
    }
}

/* All fits choose the lowest address when equally suitable. Next fit
   begins at the previous allocation's end, even inside a merged hole. */
static Block *find_block(Block *head, const char *algo, int size,
                         int cursor, int *start)
{
    Block *best = NULL;
    if (!strcmp(algo, "next")) {
        for (int pass = 0; pass < 2; pass++) {
            for (Block *b = head; b; b = b->next) {
                if (b->pid)
                    continue;
                int at = b->start;
                if (!pass && at < cursor)
                    at = cursor;
                if (pass && at >= cursor)
                    continue;
                if (at < b->start + b->size &&
                    b->start + b->size - at >= size) {
                    *start = at;
                    return b;
                }
            }
        }
        return NULL;
    }
    for (Block *b = head; b; b = b->next) {
        if (b->pid || b->size < size)
            continue;
        if (!best || (!strcmp(algo, "best") && b->size < best->size) ||
            (!strcmp(algo, "worst") && b->size > best->size))
            best = b;
        if (!strcmp(algo, "first"))
            break;
    }
    if (best)
        *start = best->start;
    return best;
}

static int allocate_at(Block *b, int start, int size, int pid)
{
    int before = start - b->start;
    int after = b->size - before - size;
    Block *tail = NULL;
    Block *used = NULL;
    if (after) {
        tail = make_block(start + size, after, 0, b->next);
        if (!tail)
            return 0;
    }
    if (before) {
        used = make_block(start, size, pid, tail ? tail : b->next);
        if (!used) {
            free(tail);
            return 0;
        }
        b->size = before;
        b->next = used;
    } else {
        b->size = size;
        b->pid = pid;
        if (tail)
            b->next = tail;
    }
    return 1;
}

static int alloc_run(const char *algo, int size, const char *file)
{
    FILE *fp = fopen(file, "r");
    if (!fp)
        return error("cannot open allocation input");
    Block *head = make_block(0, size, 0, NULL);
    if (!head) {
        fclose(fp);
        return error("out of memory");
    }
    int failed = 0, cursor = 0, status = 0;
    char line[1024];
    while (fgets(line, sizeof line, fp)) {
        if (strlen(line) == sizeof(line) - 1 &&
            line[sizeof(line)-2] != '\n' && fgetc(fp) != EOF) {
            status = error("input line too long");
            break;
        }
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char *op = strtok(line, " \t\r\n");
        if (!op) continue;
        char *id = strtok(NULL, " \t\r\n");
        char *amount = strtok(NULL, " \t\r\n");
        char *extra = strtok(NULL, " \t\r\n");
        int pid, request;
        if (!id || extra || !positive(id + (id[0] == 'P'), &pid)) {
            status = error("invalid allocation request");
            break;
        }
        Block *old = head;
        while (old && old->pid != pid) old = old->next;
        if (!strcmp(op, "A") && amount && positive(amount, &request)) {
            int start;
            Block *b = old ? NULL : find_block(head, algo, request, cursor, &start);
            if (!b) {
                printf("FAIL A P%d %d\n", pid, request);
                failed++;
            } else if (!allocate_at(b, start, request, pid)) {
                status = error("out of memory");
                break;
            } else {
                cursor = (start + request) % size;
            }
        } else if (!strcmp(op, "F") && !amount) {
            if (!old) {
                printf("FAIL F P%d\n", pid);
                failed++;
            } else {
                old->pid = 0;
                merge_free(head);
            }
        } else {
            status = error("invalid allocation request");
            break;
        }
        print_map(head);
    }
    if (ferror(fp)) status = error("cannot read allocation input");
    if (!status) {
        int total = 0, largest = 0, holes = 0;
        for (Block *b = head; b; b = b->next) {
            if (b->pid) continue;
            total += b->size;
            if (b->size > largest) largest = b->size;
            holes++;
        }
        printf("Failed requests: %d\nTotal free memory: %d KB\n"
               "Largest hole: %d KB\nNumber of holes: %d\n"
               "External fragmentation: %.4f\n", failed, total, largest, holes,
               total ? 1.0 - (double)largest / total : 0.0);
    }
    destroy_map(head);
    fclose(fp);
    return status;
}

typedef struct {
    uint64_t page;
    int loaded, last, frequency, used, next, referenced;
} Frame;

typedef struct {
    uint64_t page, offset;
    int next;
} Ref;

typedef struct {
    uint64_t page;
    int index;
} Occurrence;

static int compare_occurrence(const void *a, const void *b)
{
    const Occurrence *x = a, *y = b;
    if (x->page != y->page) return x->page < y->page ? -1 : 1;
    return (x->index > y->index) - (x->index < y->index);
}

/* Precompute the next use of each reference for deterministic OPT. */
static int next_uses(Ref *refs, int count)
{
    Occurrence *occ = malloc((size_t)count * sizeof(*occ));
    if (!occ && count) return 0;
    for (int i = 0; i < count; i++) occ[i] = (Occurrence){refs[i].page, i};
    qsort(occ, (size_t)count, sizeof(*occ), compare_occurrence);
    for (int i = 0; i < count; i++)
        refs[occ[i].index].next = i + 1 < count && occ[i].page == occ[i+1].page
                                  ? occ[i+1].index : INT_MAX;
    free(occ);
    return 1;
}

static int page_run(const char *algo, int nframes, int page_size,
                    int pages, int trace, const char *file)
{
    FILE *fp = fopen(file, "r");
    if (!fp) return error("cannot open page input");
    Ref *refs = malloc(MAX_REFERENCES * sizeof(*refs));
    Frame *frames = calloc((size_t)nframes, sizeof(*frames));
    if (!refs || !frames) {
        free(refs); free(frames); fclose(fp);
        return error("out of memory");
    }
    char line[4096];
    int count = 0, status = 0;
    while (fgets(line, sizeof line, fp)) {
        if (strlen(line) == sizeof(line) - 1 &&
            !strchr(" \t\r\n", line[sizeof(line)-2]) && !feof(fp)) {
            int next = fgetc(fp);
            if (next != EOF && !strchr(" \t\r\n", next)) {
                status = error("page token crosses input buffer");
                goto done;
            }
        }
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char *token = strtok(line, " \t\r\n");
        while (token) {
            char *end;
            errno = 0;
            uint64_t address = strtoull(token, &end, 10);
            if (*token == '-' || errno || end == token || *end ||
                count >= MAX_REFERENCES) {
                status = error("invalid page reference");
                goto done;
            }
            refs[count++] = (Ref){pages ? address : address / (uint64_t)page_size,
                                 pages ? 0 : address % (uint64_t)page_size, INT_MAX};
            token = strtok(NULL, " \t\r\n");
        }
    }
    if (ferror(fp)) { status = error("cannot read page input"); goto done; }
    if (!count) { status = error("empty page input"); goto done; }
    if (!next_uses(refs, count)) { status = error("out of memory"); goto done; }
    int faults = 0, clock_hand = 0;
    for (int i = 0; i < count; i++) {
        uint64_t page = refs[i].page, old = 0;
        int frame = -1, victim = 0, hit = 0;
        for (int f = 0; f < nframes; f++) {
            if (frames[f].used && frames[f].page == page) {
                frame = f;
                hit = 1;
                break;
            }
        }
        if (!hit) {
            faults++;
            for (int f = 0; f < nframes; f++)
                if (!frames[f].used) { frame = f; break; }
            if (frame < 0) {
                frame = 0;
                if (!strcmp(algo, "clock")) {
                    while (frames[clock_hand].referenced) {
                        frames[clock_hand].referenced = 0;
                        clock_hand = (clock_hand + 1) % nframes;
                    }
                    frame = clock_hand;
                    clock_hand = (clock_hand + 1) % nframes;
                } else for (int f = 1; f < nframes; f++) {
                    Frame *x = &frames[f], *y = &frames[frame];
                    int better = 0;
                    if (!strcmp(algo, "fifo")) better = x->loaded < y->loaded;
                    else if (!strcmp(algo, "lru")) better = x->last < y->last;
                    else if (!strcmp(algo, "opt"))
                        better = x->next > y->next ||
                                (x->next == y->next && x->page < y->page);
                    else if (!strcmp(algo, "lfu"))
                        better = x->frequency < y->frequency ||
                                (x->frequency == y->frequency && x->loaded < y->loaded);
                    if (better) frame = f;
                }
                victim = 1;
                old = frames[frame].page;
            }
            frames[frame] = (Frame){page, i, i, 1, 1, refs[i].next, 1};
        } else {
            frames[frame].last = i;
            frames[frame].frequency++;
            frames[frame].referenced = 1;
            frames[frame].next = refs[i].next;
        }
        if (trace || !pages) {
            printf("page=%" PRIu64 " %s", page, hit ? "HIT" : "FAULT");
            if (victim) printf(" victim=%" PRIu64, old);
            if (trace) {
                printf(" frames=[");
                for (int f = 0; f < nframes; f++) {
                    if (f) putchar(' ');
                    if (frames[f].used) printf("%" PRIu64, frames[f].page);
                    else putchar('-');
                }
                putchar(']');
            }
            if (!pages)
                printf(" offset=%" PRIu64 " physical=%" PRIu64,
                       refs[i].offset, (uint64_t)frame * (uint64_t)page_size + refs[i].offset);
            putchar('\n');
        }
    }
    printf("References: %d\nPage faults: %d\nHit ratio: %.4f\n",
           count, faults, (double)(count - faults) / count);
done:
    fclose(fp);
    free(frames);
    free(refs);
    return status;
}

int mem_command(int argc, char *argv[])
{
    if (argc < 2) return error("usage: minios mem alloc|page ...");
    const char *mode = argv[1], *algo = NULL, *file = NULL;
    int size = 0, frames = 0, page_size = 0, trace = 0, pages = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-a")) {
            if (++i >= argc || algo) return error("invalid algorithm");
            algo = argv[i];
        } else if (!strcmp(argv[i], "-m")) {
            if (++i >= argc || !positive(argv[i], &size)) return error("invalid memory size");
        } else if (!strcmp(argv[i], "-f")) {
            if (++i >= argc || !positive(argv[i], &frames) || frames > MAX_FRAMES)
                return error("invalid frame count");
        } else if (!strcmp(argv[i], "-p")) {
            if (++i >= argc || !positive(argv[i], &page_size)) return error("invalid page size");
        } else if (!strcmp(argv[i], "--trace")) trace = 1;
        else if (!strcmp(argv[i], "--pages")) pages = 1;
        else if (!file && argv[i][0] != '-') file = argv[i];
        else return error("unknown memory argument");
    }
    if (!algo || !file) return error("algorithm and input file required");
    if (!strcmp(mode, "alloc")) {
        if (!strcmp(algo, "buddy")) return error("not implemented");
        if (strcmp(algo, "first") && strcmp(algo, "best") &&
            strcmp(algo, "worst") && strcmp(algo, "next")) return error("unknown allocator");
        if (!size || frames || page_size || pages || trace) return error("invalid allocator options");
        return alloc_run(algo, size, file);
    }
    if (!strcmp(mode, "page")) {
        if (strcmp(algo, "fifo") && strcmp(algo, "lru") &&
            strcmp(algo, "opt") && strcmp(algo, "lfu") && strcmp(algo, "clock")) return error("unknown replacement algorithm");
        if (!frames || size || (pages == (page_size > 0))) return error("invalid paging options");
        return page_run(algo, frames, page_size, pages, trace, file);
    }
    return error("unknown memory command");
}
