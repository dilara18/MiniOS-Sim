#include "gen.h"

static uint32_t x;

void gen_seed(uint32_t seed)
{
    x = seed & 0x7fffffffu;
}

/* Generator given in section 8.2 of the assignment. */
uint32_t gen_next(uint32_t k)
{
    x = (x * 1103515245u + 12345u) & 0x7fffffffu;
    return (x >> 16) % k;
}
