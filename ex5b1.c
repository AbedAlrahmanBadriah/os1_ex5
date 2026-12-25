// TODO: name + ID
/*
 * ex5b1.c — OS1 Exercise #5, Program B: Prime Server
 *
 * Allocates a System V shared-memory segment of 3 integers using
 * ftok(".", 'p') and serves primality checks to clients:
 *   cell #0: 0 = no client, >0 = client PID
 *   cell #1: 0 = idle, 1 = number ready to check,
 *            2 = prime, 3 = composite (numbers < 2, including 0 and 1, are composite)
 *   cell #2: integer to test for primality
 *
 * Produces no output during normal operation. Frees the shared-memory
 * segment and exits cleanly on SIGINT.
 *
 * Compile:
 *   gcc -Wall -o ex5b1 ex5b1.c
 *
 * Run:
 *   ./ex5b1 &
 */

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

const int PRIME_SHM_CELLS = 3;
const int STATUS_IDLE = 0;
const int STATUS_REQUEST = 1;
const int STATUS_PRIME = 2;
const int STATUS_COMPOSITE = 3;
const char FTOK_PATH[] = ".";
const char FTOK_PROJ_ID = 'p';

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

    int id = shmget(key, PRIME_SHM_CELLS * sizeof(int),
                    IPC_CREAT | IPC_EXCL | 0600);
    if (id == -1 && errno == EEXIST) {
        int old_id = shmget(key, 0, 0600);
        if (old_id != -1) {
            if (shmctl(old_id, IPC_RMID, NULL) == -1) {
                perror("shmctl IPC_RMID (stale segment) failed");
                exit(EXIT_FAILURE);
            }
        }
        id = shmget(key, PRIME_SHM_CELLS * sizeof(int),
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

    for (int i = 0; i < PRIME_SHM_CELLS; i++) {
        ptr[i] = 0;
    }

    *out_shm_id = id;
    return ptr;
}

// =========================================================================
// Return 1 if num is prime, 0 otherwise (numbers < 2 are not prime).
int is_prime(int num)
{
    if (num < 2) {
        return 0;
    }
    for (int i = 2; i <= num / i; i++) {
        if (num % i == 0) {
            return 0;
        }
    }
    return 1;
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

        // Serve requests from the current client until it zeroes cell #0.
        while (shm_ptr[0] > 0) {
            if (shm_ptr[1] == STATUS_REQUEST) {
                int num = shm_ptr[2];
                if (is_prime(num)) {
                    shm_ptr[1] = STATUS_PRIME;
                } else {
                    shm_ptr[1] = STATUS_COMPOSITE;
                }
            } else {
                sleep(1);
            }
        }
    }

    return EXIT_SUCCESS;
}
