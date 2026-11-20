#include "contracts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main() {
    char command[256];
    char out_buf[512];
    int len;

    len = snprintf(out_buf, sizeof(out_buf), "Program 1 (Compile-time linking). Enter commands:\n");
    write(STDOUT_FILENO, out_buf, len);

    while (1) {
        int bytes_read = read(STDIN_FILENO, command, sizeof(command) - 1);
        if (bytes_read <= 0)
            break;

        command[bytes_read] = '\0';

        while (bytes_read > 0 && (command[bytes_read - 1] == '\n' || command[bytes_read - 1] == '\r')) {
            command[bytes_read - 1] = '\0';
            bytes_read--;
        }

        if (command[0] == '1') {
            char *ptr = command + 1;
            while (*ptr == ' ') 
                ptr++;
            int a = atoi(ptr);
            while (*ptr != ' ' && *ptr != '\0')
                ptr++;
            while (*ptr == ' ') 
                ptr++;
            int b = atoi(ptr);
            int res = prime_count(a, b);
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
            float res = area(a, b);
            len = snprintf(out_buf, sizeof(out_buf), "Result area: %f\n", res);
            write(STDOUT_FILENO, out_buf, len);
        } else {
            len = snprintf(out_buf, sizeof(out_buf), "Unknown command\n");
            write(STDOUT_FILENO, out_buf, len);
        }
    }

    return 0;
}