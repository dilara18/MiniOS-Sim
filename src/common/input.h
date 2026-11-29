#ifndef INPUT_H
#define INPUT_H

#include "process.h"

int load_processes(const char *filename,
                   Process processes[],
                   int *count,
                   int max_processes);

#endif
