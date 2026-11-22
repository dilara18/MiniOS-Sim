
#include <stdio.h>
#include "ready_queue.h"

void init_queue(ReadyQueue *q)
{
    q->front = 0;
    q->rear = -1;
    q->count = 0;
}

int is_empty(ReadyQueue *q)
{
    return q->count == 0;
}

int is_full(ReadyQueue *q)
{
    return q->count == MAX_PROCESSES;
}

int enqueue(ReadyQueue *q, Process *p)
{
    if (is_full(q) || p == NULL)
        return 0;

    q->rear = (q->rear + 1) % MAX_PROCESSES;
    q->items[q->rear] = p;
    q->count++;

    return 1;
}

Process *dequeue(ReadyQueue *q)
{
    if (is_empty(q))
        return NULL;

    Process *p = q->items[q->front];

    q->front = (q->front + 1) % MAX_PROCESSES;
    q->count--;

    return p;
}
