// TODO: name + ID
/*
 * ex5b2.c — OS1 Exercise #5, Program B: Arithmetic Server
 *
 * Allocates a System V shared-memory segment of 6 integers using
 * ftok(".", 'a') and evaluates left-to-right integer arithmetic expressions
 * step by step (no operator precedence, no parentheses):
 *   cell #0: 0 = no client, >0 = client PID
 *   cell #1: operation ASCII code ('+', '-', '*', '/', or 'e' for END)
 *   cell #2: operand integer to apply to the accumulated result
 *   cell #3: unused (kept 0 to preserve exact spec cell numbering)
 *   cell #4: 1 = operation & operand (or END) ready, 0 = read by server
 *   cell #5: final integer result written by server when operation is 'e'
 *
 * Initial-value handshake:
 *   The server initializes result = 0 for each client exercise. The front end
 *   sends the first operand with operation '+' so 0 + first = first.
 *   When the client sends cell #1 = 'e' with cell #4 = 1, the server writes
 *   the final result into cell #5, clears cell #4 to 0, and resets result to 0
 *   for the next exercise.
 *
 * Produces no output during normal operation. Frees the shared-memory
 * segment and exits cleanly on SIGINT.
 *
 * Compile:
 *   gcc -Wall -o ex5b2 ex5b2.c
 *
 * Run:
 *   ./ex5b2 &
 */

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

const int ARITH_SHM_CELLS = 6;
const char OP_END = 'e';
const char FTOK_PATH[] = ".";
const char FTOK_PROJ_ID = 'a';

int shm_id = -1;
int *shm_ptr = NULL;

// =========================================================================
// Signal handler for SIGINT: detach and remove the shared memory segment.
void handle_sigint(int sig)
{
    (void)sig;
    if (shm_ptr != NULL && shm_ptr != (int *)-1) {
        shmdt(shm_ptr);
    }
    if (shm_id != -1) {
        shmctl(shm_id, IPC_RMID, NULL);
    }
    exit(EXIT_SUCCESS);
}

// =========================================================================
// Create fresh shared memory segment (removing any stale segment first).
int *create_shared_memory(int *out_shm_id)
{
    key_t key = ftok(FTOK_PATH, FTOK_PROJ_ID);
    if (key == -1) {
        perror("ftok failed");
        exit(EXIT_FAILURE);
    }

    int id = shmget(key, ARITH_SHM_CELLS * sizeof(int),
                    IPC_CREAT | IPC_EXCL | 0600);
    if (id == -1 && errno == EEXIST) {
        int old_id = shmget(key, 0, 0600);
        if (old_id != -1) {
            if (shmctl(old_id, IPC_RMID, NULL) == -1) {
                perror("shmctl IPC_RMID (stale segment) failed");
                exit(EXIT_FAILURE);
            }
        }
        id = shmget(key, ARITH_SHM_CELLS * sizeof(int),
                    IPC_CREAT | IPC_EXCL | 0600);
    }

    if (id == -1) {
        perror("shmget failed");
        exit(EXIT_FAILURE);
    }

    int *ptr = (int *)shmat(id, NULL, 0);
    if (ptr == (int *)-1) {
        perror("shmat failed");
        shmctl(id, IPC_RMID, NULL);
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < ARITH_SHM_CELLS; i++) {
        ptr[i] = 0;
    }

    *out_shm_id = id;
    return ptr;
}

// =========================================================================
int main(void)
{
    if (signal(SIGINT, handle_sigint) == SIG_ERR) {
        perror("signal failed");
        exit(EXIT_FAILURE);
    }

    shm_ptr = create_shared_memory(&shm_id);

    while (1) {
        // Wait for a client to reserve cell #0 with its PID.
        while (shm_ptr[0] == 0) {
            sleep(1);
        }

        int result = 0;
        while (shm_ptr[0] > 0) {
            if (shm_ptr[4] == 1) {
                int op = shm_ptr[1];
                int val = shm_ptr[2];

                if (op == OP_END) {
                    shm_ptr[5] = result;
                    shm_ptr[4] = 0;
                    break;
                }

                if (op == '+') {
                    result += val;
                } else if (op == '-') {
                    result -= val;
                } else if (op == '*') {
                    result *= val;
                } else if (op == '/') {
                    result /= val;
                }

                shm_ptr[4] = 0;
            } else {
                sleep(1);
            }
        }
    }

    return EXIT_SUCCESS;
}
