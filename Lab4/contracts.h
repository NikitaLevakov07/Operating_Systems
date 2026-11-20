#ifndef __CONTRACTS_H
#define __CONTRACTS_H

int prime_count(int a, int b);
float area(float a, float b);

typedef int prime_func(int a, int b);
typedef float area_func(float a, float b);

#endif