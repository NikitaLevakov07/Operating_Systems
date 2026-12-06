#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>

#define PORT 8080

int sock;

void print_str(const char *str) {
    write(STDOUT_FILENO, str, strlen(str));
}

void* receive_thread(void* arg) {
    (void)arg;
    char buffer[1024];

    while (1) {
        memset(buffer, 0, sizeof(buffer));
        int bytes_read = recv(sock, buffer, sizeof(buffer) - 1, 0);

        if (bytes_read <= 0) {
            print_str("\n[Server disconnected]\n");
            exit(0);
        }

        buffer[bytes_read] = '\0';

        char out_buf[1100];
        int len = snprintf(out_buf, sizeof(out_buf), "\n[Server]: %s> ", buffer);
        write(STDOUT_FILENO, out_buf, len);
    }
    return NULL;
}

int main() {
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == -1) { perror("socket"); return 1; }

    struct sockaddr_in server_addr = {0};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    char buffer[1024];
    char login[32];

    print_str("Enter login: ");
    int n = read(STDIN_FILENO, login, sizeof(login) - 1);
    if (n <= 0) { close(sock); return 1; }
    login[n] = '\0';
    login[strcspn(login, "\n")] = '\0';

    send(sock, login, strlen(login), 0);

    int bytes_read = recv(sock, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        print_str("Server disconnected.\n");
        close(sock);
        return 1;
    }

    buffer[bytes_read] = '\0';
    print_str(buffer);

    if (strncmp(buffer, "WELCOME", 7) != 0) {
        close(sock);
        return 1;
    }

    pthread_t recv_tid;
    pthread_create(&recv_tid, NULL, receive_thread, NULL);
    pthread_detach(recv_tid);

    print_str("\nCommands:\n");
    print_str("  CREATE <name> - create game\n");
    print_str("  LIST          - show available games\n");
    print_str("  JOIN <name>   - join game\n");
    print_str("  SHOT <x> <y>  - make a shot\n");
    print_str("  MYBOARD       - show your board\n");
    print_str("  ENEMYBOARD    - show enemy board\n");
    print_str("  STATS         - show statistics\n");
    print_str("  QUIT          - exit\n");

    while (1) {
        print_str("> ");

        char input[256];
        int r = read(STDIN_FILENO, input, sizeof(input) - 1);
        if (r <= 0) break;

        input[r] = '\0';
        input[strcspn(input, "\n")] = '\0';

        if (strlen(input) == 0) continue;

        send(sock, input, strlen(input), 0);

        if (strcmp(input, "QUIT") == 0) break;
    }

    close(sock);
    return 0;
}