#include "contracts.h"
#include <stdlib.h>
#include <string.h>

int prime_count(int a, int b) {
    if (b < 2) 
        return 0;

    char *sieve = (char*)malloc(b + 1);
    memset(sieve, 1, b + 1);
    sieve[0] = sieve[1] = 0;

    for (int p = 2; p * p <= b; p++) {
        if (sieve[p]) {
            for (int i = p * p; i <= b; i += p)
                sieve[i] = 0;
        }
    }

    int count = 0;
    int start = (a < 2) ? 2 : a;

    for (int i = start; i <= b; i++) {
        if (sieve[i])
            count++;
    }

    free(sieve);
    return count;
}

float area(float a, float b) {
    return 0.5f * a * b;
}