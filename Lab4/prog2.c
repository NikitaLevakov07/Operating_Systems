#include "contracts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>

#define LIB1_PATH "./lib1.so"
#define LIB2_PATH "./lib2.so"

static prime_func *p_count;
static area_func *calc_area;

static int prime_stub(int a, int b) {
    (void)a;
    (void)b;
    return 0;
}

static float area_stub(float a, float b) {
    (void)a;
    (void)b;
    return 0.0f;
}

int main() {
    void *current_lib = NULL;
    int current_lib_num = 0;
    char out_buf[512];
    int len;

    current_lib = dlopen(LIB1_PATH, RTLD_LAZY);

    if (!current_lib) {
        len = snprintf(out_buf, sizeof(out_buf), "Error: failed to load lib1. Using stubs\n");
        write(STDOUT_FILENO, out_buf, len);
        p_count = prime_stub;
        calc_area = area_stub;
    } else {
        p_count = (prime_func*)dlsym(current_lib, "prime_count");
        calc_area = (area_func*)dlsym(current_lib, "area");
        if (!p_count) 
            p_count = prime_stub;
        if (!calc_area) 
            calc_area = area_stub;
        current_lib_num = 1;
    }

    len = snprintf(out_buf, sizeof(out_buf), "Program 2 (Runtime linking). Loaded lib%d\n", current_lib_num);
    write(STDOUT_FILENO, out_buf, len);

    char command[256];

    while (1) {
        int bytes_read = read(STDIN_FILENO, command, sizeof(command) - 1);
        if (bytes_read <= 0)
            break;

        command[bytes_read] = '\0';

        while (bytes_read > 0 && (command[bytes_read - 1] == '\n' || command[bytes_read - 1] == '\r')) {
            command[bytes_read - 1] = '\0';
            bytes_read--;
        }

        if (command[0] == '0') {
            if (current_lib) 
                dlclose(current_lib);

            if (current_lib_num == 1) {
                current_lib = dlopen(LIB2_PATH, RTLD_LAZY);
                current_lib_num = 2;
            } else {
                current_lib = dlopen(LIB1_PATH, RTLD_LAZY);
                current_lib_num = 1;
            }

            if (!current_lib) {
                len = snprintf(out_buf, sizeof(out_buf), "Error: failed to load library. Using stubs\n");
                write(STDOUT_FILENO, out_buf, len);
                p_count = prime_stub;
                calc_area = area_stub;
            } else {
                p_count = (prime_func*)dlsym(current_lib, "prime_count");
                calc_area = (area_func*)dlsym(current_lib, "area");
                if (!p_count) 
                    p_count = prime_stub;
                if (!calc_area) 
                    calc_area = area_stub;
                len = snprintf(out_buf, sizeof(out_buf), "Switched to lib%d\n", current_lib_num);
                write(STDOUT_FILENO, out_buf, len);
            }
        } else if (command[0] == '1') {
            char *ptr = command + 1;
            while (*ptr == ' ') 
                ptr++;
            int a = atoi(ptr);
            while (*ptr != ' ' && *ptr != '\0') 
                ptr++;
            while (*ptr == ' ') 
                ptr++;
            int b = atoi(ptr);
            int res = p_count(a, b);
            len = snprintf(out_buf, sizeof(out_buf), "Result prime_count: %d\n", res);
            write(STDOUT_FILENO, out_buf, len);
        } else if (command[0] == '2') {
            char *ptr = command + 1;
            while (*ptr == ' ') 
                ptr++;
            float a = atof(ptr);
            while (*ptr != ' ' && *ptr != '\0') 
                ptr++;
            while (*ptr == ' ') 
                ptr++;
            float b = atof(ptr);
            float res = calc_area(a, b);
            len = snprintf(out_buf, sizeof(out_buf), "Result area: %f\n", res);
            write(STDOUT_FILENO, out_buf, len);
        } else {
            len = snprintf(out_buf, sizeof(out_buf), "Unknown command\n");
            write(STDOUT_FILENO, out_buf, len);
        }
    }

    if (current_lib) 
        dlclose(current_lib);
    return 0;
}