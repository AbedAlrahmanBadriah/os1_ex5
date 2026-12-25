// TODO: name + ID
/*
 * ex5a1.c — OS1 Exercise #5, Program A: Progress Manager
 *
 * Manages a shared-memory competition between two independent competitor
 * processes (ex5a2). Allocates (or attaches to, if a competitor started first)
 * a System V shared-memory segment of 4 integers using ftok(".", '5'):
 *   cell #0: value drawn by competitor #0 (1..10), 0 at round start
 *   cell #1: value drawn by competitor #1 (1..10), 0 at round start
 *   cell #2: accumulated total of competitor #0 after adding round max, 0 at start
 *   cell #3: accumulated total of competitor #1 after adding round max, 0 at start
 *
 * Spec interpretation:
 *   Each round, both competitors draw a number in 1..10 into cell #0/#1,
 *   add max(cell #0, cell #1) to their running total, and write their total
 *   into cell #2/#3 (resolving the spec's typo "cell #3 or #4").
 *   When the manager sees all 4 cells > 0, it checks whether both totals
 *   (cell #2 and cell #3) exceed 100. If so, it detaches and frees the shared
 *   memory and exits; otherwise it zeroes all 4 cells to start the next round.
 *
 * Compile:
 *   gcc -Wall -o ex5a1 ex5a1.c
 *
 * Run (together with two competitors):
 *   ./ex5a1 &
 *   ./ex5a2 0 12345 &
 *   ./ex5a2 1 67890 &
 *   wait
 */

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

const int SHM_CELLS = 4;
const int TARGET_SCORE = 100;
const char FTOK_PATH[] = ".";
const char FTOK_PROJ_ID = '5';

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
// Create or attach to the shared memory segment. Zeroes cells if created.
int *init_shared_memory(int *out_shm_id)
{
    key_t key = ftok(FTOK_PATH, FTOK_PROJ_ID);
    if (key == -1) {
        perror("ftok failed");
        exit(EXIT_FAILURE);
    }

    int created = 0;
    int id = shmget(key, SHM_CELLS * sizeof(int), IPC_CREAT | IPC_EXCL | 0600);
    if (id == -1) {
        if (errno == EEXIST) {
            id = shmget(key, SHM_CELLS * sizeof(int), 0600);
            if (id == -1) {
                perror("shmget (attach) failed");
                exit(EXIT_FAILURE);
            }
        } else {
            perror("shmget (create) failed");
            exit(EXIT_FAILURE);
        }
    } else {
        created = 1;
    }

    int *ptr = (int *)shmat(id, NULL, 0);
    if (ptr == (int *)-1) {
        perror("shmat failed");
        exit(EXIT_FAILURE);
    }

    if (created) {
        for (int i = 0; i < SHM_CELLS; i++) {
            ptr[i] = 0;
        }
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

    shm_ptr = init_shared_memory(&shm_id);

    int round = 0;
    while (1) {
        while (shm_ptr[0] == 0 || shm_ptr[1] == 0 ||
               shm_ptr[2] == 0 || shm_ptr[3] == 0) {
            sleep(1);
        }

        round++;
        printf("Round %d: comp0 drew %d (total=%d), comp1 drew %d (total=%d)\n",
               round, shm_ptr[0], shm_ptr[2], shm_ptr[1], shm_ptr[3]);
        fflush(stdout);

        if (shm_ptr[2] > TARGET_SCORE && shm_ptr[3] > TARGET_SCORE) {
            printf("Manager: both competitors passed %d. Cleaning up and exiting.\n",
                   TARGET_SCORE);
            fflush(stdout);
            break;
        }

        // Zero draw cells first, then total cells last so competitors only
        // begin the next round once all four cells are reset to 0.
        shm_ptr[0] = 0;
        shm_ptr[1] = 0;
        shm_ptr[2] = 0;
        shm_ptr[3] = 0;
    }

    if (shmdt(shm_ptr) == -1) {
        perror("shmdt failed");
        exit(EXIT_FAILURE);
    }
    shm_ptr = NULL;

    if (shmctl(shm_id, IPC_RMID, NULL) == -1) {
        perror("shmctl IPC_RMID failed");
        exit(EXIT_FAILURE);
    }
    shm_id = -1;

    return EXIT_SUCCESS;
}
