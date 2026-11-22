
#ifndef READY_QUEUE_H
#define READY_QUEUE_H

#include "../common/process.h"

#define MAX_PROCESSES 32

typedef struct {
    Process *items[MAX_PROCESSES];
    int front;
    int rear;
    int count;
} ReadyQueue;

void init_queue(ReadyQueue *q);
int enqueue(ReadyQueue *q, Process *p);
Process *dequeue(ReadyQueue *q);
int is_empty(ReadyQueue *q);
int is_full(ReadyQueue *q);

#endif
