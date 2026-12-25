// TODO: name + ID
/*
 * ex5b3.c — OS1 Exercise #5, Program B: Front-End Client
 *
 * Attaches to the existing System V shared-memory segments created by the
 * prime server (ex5b1, ftok(".", 'p')) and the arithmetic server (ex5b2,
 * ftok(".", 'a')). Reads user commands in a loop:
 *   p <n1> <n2> ... 0  : checks primality of each number until 0 ends the list;
 *                        prints 1 for prime and 0 for composite (note: server
 *                        returns 2=prime, 3=composite in cell #1).
 *   a <expression>     : evaluates left-to-right integer arithmetic (e.g.
 *                        "a 3 + 4 * 2" -> 14, supports negative numbers and
 *                        with or without spaces); sends first number as '+'
 *                        and signals END with cell #1 = 'e'.
 *   e                  : exits the front end.
 *
 * Compile:
 *   gcc -Wall -o ex5b3 ex5b3.c
 *
 * Run (after starting ex5b1 and ex5b2):
 *   ./ex5b3
 */

#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

const int PRIME_SHM_CELLS = 3;
const int ARITH_SHM_CELLS = 6;
const int STATUS_REQUEST = 1;
const int STATUS_PRIME = 2;
const int STATUS_COMPOSITE = 3;
const char OP_END = 'e';
const char FTOK_PATH[] = ".";
const char PRIME_PROJ_ID = 'p';
const char ARITH_PROJ_ID = 'a';
#define MAX_LINE 1024

// =========================================================================
// Attach to an already-existing shared-memory segment created by a server.
int *attach_server_shm(char proj_id, int num_cells, const char *server_name)
{
    key_t key = ftok(FTOK_PATH, proj_id);
    if (key == -1) {
        perror("ftok failed");
        exit(EXIT_FAILURE);
    }

    int id = shmget(key, num_cells * sizeof(int), 0600);
    if (id == -1) {
        fprintf(stderr, "Error: cannot connect to %s (make sure it is running)\n",
                server_name);
        perror("shmget failed");
        exit(EXIT_FAILURE);
    }

    int *ptr = (int *)shmat(id, NULL, 0);
    if (ptr == (int *)-1) {
        perror("shmat failed");
        exit(EXIT_FAILURE);
    }

    return ptr;
}

// =========================================================================
// Handle a 'p' command: read integers until 0 and query the prime server.
void handle_prime_command(int *prime_shm)
{
    // Wait until the prime server is free.
    while (prime_shm[0] != 0) {
        sleep(1);
    }

    // Reserve the prime server with this process's PID.
    prime_shm[1] = 0;
    prime_shm[2] = 0;
    prime_shm[0] = (int)getpid();

    int num;
    int first = 1;
    while (scanf("%d", &num) == 1 && num != 0) {
        prime_shm[2] = num;
        prime_shm[1] = STATUS_REQUEST;

        while (prime_shm[1] != STATUS_PRIME &&
               prime_shm[1] != STATUS_COMPOSITE) {
            sleep(1);
        }

        if (!first) {
            printf(" ");
        }
        printf("%d", (prime_shm[1] == STATUS_PRIME) ? 1 : 0);
        first = 0;
    }

    printf("\n");
    fflush(stdout);

    // Release the prime server (zero status before PID).
    prime_shm[1] = 0;
    prime_shm[2] = 0;
    prime_shm[0] = 0;
}

// =========================================================================
// Send one arithmetic step (op, val) to the server and wait for cell #4 == 0.
void send_arith_step(int *arith_shm, int op, int val)
{
    arith_shm[1] = op;
    arith_shm[2] = val;
    arith_shm[4] = 1;

    while (arith_shm[4] != 0) {
        sleep(1);
    }
}

// =========================================================================
// Handle an 'a' command: read rest of line and send operations to server.
void handle_arith_command(int *arith_shm)
{
    char line[MAX_LINE];
    if (fgets(line, sizeof(line), stdin) == NULL) {
        return;
    }

    char *p = line;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p == '\0' || *p == '\n' || *p == '\r') {
        return;
    }

    char *end = NULL;
    int first_num = (int)strtol(p, &end, 10);
    if (end == p) {
        return;
    }
    p = end;

    // Wait until the arithmetic server is free.
    while (arith_shm[0] != 0) {
        sleep(1);
    }

    // Reserve the arithmetic server with this process's PID.
    for (int i = 1; i < ARITH_SHM_CELLS; i++) {
        arith_shm[i] = 0;
    }
    arith_shm[0] = (int)getpid();

    // Send the first number as '+' so server starts from 0 + first_num.
    send_arith_step(arith_shm, '+', first_num);

    // Parse and send each remaining (operator, operand) pair left-to-right.
    while (1) {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0' || *p == '\n' || *p == '\r') {
            break;
        }

        char op = *p;
        if (op != '+' && op != '-' && op != '*' && op != '/') {
            break;
        }
        p++;

        while (*p == ' ' || *p == '\t') {
            p++;
        }

        int operand = (int)strtol(p, &end, 10);
        if (end == p) {
            break;
        }
        p = end;

        send_arith_step(arith_shm, (int)op, operand);
    }

    // Signal END ('e') and read final result from cell #5.
    send_arith_step(arith_shm, (int)OP_END, 0);
    int result = arith_shm[5];

    // Zero all cells (releasing cell #0 last).
    for (int i = 1; i < ARITH_SHM_CELLS; i++) {
        arith_shm[i] = 0;
    }
    arith_shm[0] = 0;

    printf("%d\n", result);
    fflush(stdout);
}

// =========================================================================
int main(void)
{
    int *prime_shm = attach_server_shm(PRIME_PROJ_ID, PRIME_SHM_CELLS,
                                       "prime server (ex5b1)");
    int *arith_shm = attach_server_shm(ARITH_PROJ_ID, ARITH_SHM_CELLS,
                                       "arithmetic server (ex5b2)");

    char cmd;
    while (scanf(" %c", &cmd) == 1) {
        if (cmd == 'e') {
            break;
        } else if (cmd == 'p') {
            handle_prime_command(prime_shm);
        } else if (cmd == 'a') {
            handle_arith_command(arith_shm);
        }
    }

    if (shmdt(prime_shm) == -1) {
        perror("shmdt (prime) failed");
        exit(EXIT_FAILURE);
    }
    if (shmdt(arith_shm) == -1) {
        perror("shmdt (arith) failed");
        exit(EXIT_FAILURE);
    }

    return EXIT_SUCCESS;
}
