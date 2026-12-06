#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <sys/socket.h>

#define PORT 8080
#define MAX_CLIENTS 10
#define MAX_GAMES 10
#define BOARD_SIZE 10
#define NUM_SHIPS 10

typedef struct {
    int socket;
    char login[32];
    int wins;
    int losses;
    int in_game;
    int board[BOARD_SIZE][BOARD_SIZE];
} Client;

typedef struct {
    char name[32];
    int player1;
    int player2;
    int turn;
    int active;
} Game;

Client clients[MAX_CLIENTS];
Game games[MAX_GAMES];

pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;

void write_str(const char *str) {
    write(STDOUT_FILENO, str, strlen(str));
}

void send_msg(int sock, const char *msg) {
    send(sock, msg, strlen(msg), 0);
}

void send_board(int board_idx, int receiver_idx, int show_ships, const char *title) {
    char msg[512];

    int offset = snprintf(msg, sizeof(msg),
        "%s\n    0 1 2 3 4 5 6 7 8 9\n", title);

    for (int i = 0; i < BOARD_SIZE; i++) {
        offset += snprintf(msg + offset, sizeof(msg) - offset,
                           "%d |", i);

        for (int j = 0; j < BOARD_SIZE; j++) {
            int cell = clients[board_idx].board[i][j];
            char symbol;

            if (cell == -1)
                symbol = 'X';
            else if (cell == -2)
                symbol = 'O';
            else if (cell > 0 && show_ships)
                symbol = 'S';
            else
                symbol = '.';

            offset += snprintf(msg + offset, sizeof(msg) - offset,
                               " %c", symbol);
        }

        offset += snprintf(msg + offset, sizeof(msg) - offset, "\n");
    }

    send_msg(clients[receiver_idx].socket, msg);
}

void place_ships(int board[BOARD_SIZE][BOARD_SIZE]) {
    memset(board, 0, sizeof(int) * BOARD_SIZE * BOARD_SIZE);

    int ships[NUM_SHIPS] = {4, 3, 3, 2, 2, 2, 1, 1, 1, 1};
    int ship_id = 1;

    for (int s = 0; s < NUM_SHIPS; s++) {
        int placed = 0;

        while (!placed) {
            int x = rand() % BOARD_SIZE;
            int y = rand() % BOARD_SIZE;
            int dir = rand() % 2;
            int invalid = 1;

            for (int k = 0; k < ships[s]; k++) {
                int nx = x + (dir == 0 ? k : 0);
                int ny = y + (dir == 1 ? k : 0);

                if (nx >= BOARD_SIZE || ny >= BOARD_SIZE) {
                    invalid = 0;
                    break;
                }

                for (int i = nx - 1; i <= nx + 1; i++) {
                    for (int j = ny - 1; j <= ny + 1; j++) {
                        if (i >= 0 && i < BOARD_SIZE && j >= 0 && j < BOARD_SIZE &&  board[i][j] != 0) 
                            invalid = 0;
                    }
                }

                if (!invalid) 
                    break;
            }

            if (invalid) {
                for (int k = 0; k < ships[s]; k++) {
                    int nx = x + (dir == 0 ? k : 0);
                    int ny = y + (dir == 1 ? k : 0);
                    board[nx][ny] = ship_id;
                }

                placed = 1;
                ship_id++;
            }
        }
    }
}

void load_stats(void) {
    int fd = open("stats.txt", O_RDONLY);
    if (fd == -1) 
        return;

    char buf[4096];
    int n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) 
        return;
    buf[n] = '\0';

    char *line = strtok(buf, "\n");
    int i = 0;
    while (line && i < MAX_CLIENTS) {
        sscanf(line, "%31s %d %d", clients[i].login, &clients[i].wins, &clients[i].losses);
        clients[i].socket = 0;
        clients[i].in_game = 0;
        i++;
        line = strtok(NULL, "\n");
    }
}

void save_stats(void) {
    int fd = open("stats.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) 
        return;

    char buf[4096];
    int offset = 0;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].login[0] != '\0') {
            offset += snprintf(buf + offset, sizeof(buf) - offset, "%s %d %d\n",
                               clients[i].login, clients[i].wins, clients[i].losses);
        }
    }
    write(fd, buf, offset);
    close(fd);
}

int find_client(const char *login) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (strcmp(clients[i].login, login) == 0 && clients[i].login[0] != '\0')
            return i;
    }
    return -1;
}

int find_game(const char *name) {
    for (int i = 0; i < MAX_GAMES; i++) {
        if (games[i].active && strcmp(games[i].name, name) == 0)
            return i;
    }
    return -1;
}

void finish_game(int game_id, int winner) {
    Game *game = &games[game_id];
    int loser = (winner == game->player1) ? game->player2 : game->player1;

    clients[winner].wins++;
    clients[loser].losses++;

    send_msg(clients[winner].socket, "YOU WIN\n");
    send_msg(clients[loser].socket, "YOU LOSE\n");

    clients[winner].in_game = 0;
    clients[loser].in_game = 0;
    game->active = 0;
    save_stats();
}

void* handle_client(void* arg) {
    int client_socket = *(int*)arg;
    free(arg);

    char buffer[1024];
    int bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) { 
        close(client_socket); 
        return NULL; 
    }

    buffer[bytes_read] = '\0';
    buffer[strcspn(buffer, "\r\n")] = '\0';

    pthread_mutex_lock(&clients_mutex);
    int idx = find_client(buffer);

    if (idx != -1 && clients[idx].socket != 0) {
        pthread_mutex_unlock(&clients_mutex);
        send_msg(client_socket, "LOGIN EXISTS\n");
        close(client_socket);
        return NULL;
    }

    if (idx == -1) {
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].login[0] == '\0') {
                idx = i;
                strcpy(clients[i].login, buffer);
                clients[i].wins = 0;
                clients[i].losses = 0;
                break;
            }
        }
    }

    if (idx == -1) {
        pthread_mutex_unlock(&clients_mutex);
        send_msg(client_socket, "SERVER FULL\n");
        close(client_socket);
        return NULL;
    }

    clients[idx].socket = client_socket;
    clients[idx].in_game = 0;
    pthread_mutex_unlock(&clients_mutex);
    send_msg(client_socket, "WELCOME\n");

    while (1) {
        memset(buffer, 0, sizeof(buffer));
        bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes_read <= 0) 
            break;
        buffer[bytes_read] = '\0';
        buffer[strcspn(buffer, "\r\n")] = '\0';

        pthread_mutex_lock(&clients_mutex);
        char command[32];
        char name[32];
        int x, y;

        if (sscanf(buffer, "%31s", command) != 1) {
            pthread_mutex_unlock(&clients_mutex);
            continue;
        }

        if (strcmp(command, "CREATE") == 0) {
            if (sscanf(buffer, "%*s %31s", name) != 1) {
                send_msg(client_socket, "INVALID NAME\n");
            } else if (clients[idx].in_game) {
                send_msg(client_socket, "ALREADY IN GAME\n");
            } else if (find_game(name) != -1) {
                send_msg(client_socket, "GAME EXISTS\n");
            } else {
                int g = -1;
                for (int i = 0; i < MAX_GAMES; i++) {
                    if (!games[i].active) { g = i; break; }
                }

                if (g == -1) {
                    send_msg(client_socket, "NO GAME SLOTS\n");
                } else {
                    strcpy(games[g].name, name);
                    games[g].player1 = idx;
                    games[g].player2 = -1;
                    games[g].turn = -1;
                    games[g].active = 1;
                    clients[idx].in_game = 1;
                    send_msg(client_socket, "GAME CREATED\n");
                }
            }
        } else if (strcmp(command, "LIST") == 0) {
            char response[512] = "GAMES: ";
            for (int i = 0; i < MAX_GAMES; i++) {
                if (games[i].active && games[i].player2 == -1) {
                    strcat(response, games[i].name);
                    strcat(response, " ");
                }
            }
            strcat(response, "\n");
            send_msg(client_socket, response);
        } else if (strcmp(command, "JOIN") == 0) {
            if (sscanf(buffer, "%*s %31s", name) != 1) {
                send_msg(client_socket, "INVALID NAME\n");
            } else if (clients[idx].in_game) {
                send_msg(client_socket, "ALREADY IN GAME\n");
            } else {
                int g = find_game(name);
                if (g == -1) {
                    send_msg(client_socket, "GAME NOT FOUND\n");
                } else if (games[g].player2 != -1) {
                    send_msg(client_socket, "GAME FULL\n");
                } else {
                    games[g].player2 = idx;
                    games[g].turn = games[g].player1;
                    clients[idx].in_game = 1;
                    place_ships(clients[games[g].player1].board);
                    place_ships(clients[idx].board);
                    send_msg(clients[games[g].player1].socket, "GAME STARTED\n");
                    send_msg(client_socket, "GAME STARTED\n");
                    send_msg(clients[games[g].player1].socket, "YOUR TURN\n");
                    send_msg(client_socket, "WAIT TURN\n");
                }
            }
        } else if (strcmp(command, "SHOT") == 0) {
            if (sscanf(buffer, "%*s %d %d", &x, &y) != 2 || x < 0 || x >= BOARD_SIZE || y < 0 || y >= BOARD_SIZE) {
                send_msg(client_socket, "INVALID COORDINATES\n");
            } else {
                int g = -1;
                for (int i = 0; i < MAX_GAMES; i++) {
                    if (games[i].active && (games[i].player1 == idx || games[i].player2 == idx)) {
                        g = i;
                        break;
                    }
                }

                if (g == -1 || games[g].player2 == -1) {
                    send_msg(client_socket, "NOT IN GAME\n");
                } else if (games[g].turn != idx) {
                    send_msg(client_socket, "NOT YOUR TURN\n");
                } else {
                    int opponent = (idx == games[g].player1) ? games[g].player2 : games[g].player1;
                    int *cell = &clients[opponent].board[x][y];

                    if (*cell == -1 || *cell == -2) {
                        send_msg(client_socket, "ALREADY SHOT\n");
                    } else if (*cell > 0) {
                        int ship_id = *cell;
                        *cell = -1;

                        int ship_alive = 0;
                        for (int i = 0; i < BOARD_SIZE; i++)
                            for (int j = 0; j < BOARD_SIZE; j++)
                                if (clients[opponent].board[i][j] == ship_id)
                                    ship_alive = 1;

                        int remaining = 0;
                        for (int i = 0; i < BOARD_SIZE; i++)
                            for (int j = 0; j < BOARD_SIZE; j++)
                                if (clients[opponent].board[i][j] > 0) 
                                    remaining++;

                        if (!ship_alive) {
                            for (int i = 0; i < BOARD_SIZE; i++) {
                                for (int j = 0; j < BOARD_SIZE; j++) {
                                    if (clients[opponent].board[i][j] == -1) {
                                        for (int dx = -1; dx <= 1; dx++) {
                                            for (int dy = -1; dy <= 1; dy++) {

                                                int nx = i + dx;
                                                int ny = j + dy;

                                                if (nx >= 0 && nx < BOARD_SIZE &&
                                                    ny >= 0 && ny < BOARD_SIZE) {

                                                    if (clients[opponent].board[nx][ny] == 0) {
                                                        clients[opponent].board[nx][ny] = -2;
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                            send_msg(client_socket, "KILL\n");
                            send_msg(clients[opponent].socket, "OPPONENT KILL\n");
                        } else {
                            send_msg(client_socket, "HIT\n");
                            send_msg(clients[opponent].socket, "OPPONENT HIT\n");
                        }

                        if (remaining == 0) {
                            finish_game(g, idx);
                        }
                    } else {
                        *cell = -2;
                        send_msg(client_socket, "MISS\n");
                        send_msg(clients[opponent].socket, "OPPONENT MISS\n");
                        games[g].turn = opponent;
                        send_msg(clients[opponent].socket, "YOUR TURN\n");
                        send_msg(client_socket, "WAIT TURN\n");
                    }
                }
            }
        
        } else if (strcmp(command, "MYBOARD") == 0) {
            int g = -1;

            for (int i = 0; i < MAX_GAMES; i++) {
                if (games[i].active &&
                    (games[i].player1 == idx || games[i].player2 == idx)) {
                    g = i;
                    break;
                }
            }

            if (g == -1 || games[g].player2 == -1) {
                send_msg(client_socket, "GAME NOT STARTED\n");
            } else {
                send_board(idx, idx, 1, "YOUR BOARD");
            }

        } else if (strcmp(command, "ENEMYBOARD") == 0) {
            int g = -1;

            for (int i = 0; i < MAX_GAMES; i++) {
                if (games[i].active &&
                    (games[i].player1 == idx || games[i].player2 == idx)) {
                    g = i;
                    break;
                }
            }

            if (g == -1 || games[g].player2 == -1) {
                send_msg(client_socket, "GAME NOT STARTED\n");
            } else {
                int opponent = (games[g].player1 == idx) ? games[g].player2 : games[g].player1;
                send_board(opponent, idx, 0, "ENEMY BOARD");
            }
                
        } else if (strcmp(command, "STATS") == 0) {
            char stats[128];
            snprintf(stats, sizeof(stats), "STATS %d %d\n", clients[idx].wins, clients[idx].losses);
            send_msg(client_socket, stats);
        } else if (strcmp(command, "QUIT") == 0) {
            pthread_mutex_unlock(&clients_mutex);
            break;
        } else {
            send_msg(client_socket, "UNKNOWN\n");
        }
        pthread_mutex_unlock(&clients_mutex);
    }

    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_GAMES; i++) {
        if (games[i].active && (games[i].player1 == idx || games[i].player2 == idx)) {
            int opponent = (games[i].player1 == idx) ? games[i].player2 : games[i].player1;
            if (opponent >= 0) {
                send_msg(clients[opponent].socket, "OPPONENT LEFT\n");
                clients[opponent].in_game = 0;
            }
            games[i].active = 0;
        }
    }
    clients[idx].socket = 0;
    clients[idx].in_game = 0;
    save_stats();
    pthread_mutex_unlock(&clients_mutex);
    close(client_socket);
    return NULL;
}

int main() {
    srand(time(NULL));
    load_stats();

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) { 
        perror("socket"); 
        return 1; 
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) { 
        perror("bind"); 
        return 1; 
    }
    if (listen(server_fd, 5) < 0) { 
        perror("listen"); 
        return 1; 
    }

    write_str("Server started on port 8080...\n");

    while (1) {
        int client_socket = accept(server_fd, NULL, NULL);
        if (client_socket < 0) 
            continue;

        int *arg = malloc(sizeof(int));
        if (arg == NULL) { 
            close(client_socket); 
            continue; 
        }
        *arg = client_socket;

        pthread_t thread;
        if (pthread_create(&thread, NULL, handle_client, arg) != 0) {
            close(client_socket);
            free(arg);
            continue;
        }
        pthread_detach(thread);
    }

    close(server_fd);
    return 0;
}