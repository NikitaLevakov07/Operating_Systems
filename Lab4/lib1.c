#include "contracts.h"

int is_prime_naive(int n) {
    if (n < 2) 
        return 0;
    
    for (int i = 2; i * i <= n; i++) {
        if (n % i == 0)
            return 0;
    }

    return 1;
}

int prime_count(int a, int b) {
    int count = 0;

    for (int i = a; i <= b; i++) {
        if (is_prime_naive(i))
            count++;
    }

    return count;
}

float area(float a, float b) {
    return a * b;
}