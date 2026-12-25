// TODO: name + ID
/*
 * ex5a2.c — OS1 Exercise #5, Program A: Competitor
 *
 * Competitor process (id 0 or 1) that plays rounds with another competitor
 * and a progress manager (ex5a1) through a System V shared-memory segment of
 * 4 integers created with ftok(".", '5'):
 *   cell #0: value drawn by competitor #0 (1..10), 0 at round start
 *   cell #1: value drawn by competitor #1 (1..10), 0 at round start
 *   cell #2: accumulated total of competitor #0 after adding round max, 0 at start
 *   cell #3: accumulated total of competitor #1 after adding round max, 0 at start
 *
 * Spec interpretations:
 *   1. Each competitor adds max(cell #0, cell #1) to its running total and
 *      writes that total into cell #2 (id 0) or cell #3 (id 1), resolving the
 *      spec's typo "cell #3 or #4".
 *   2. To avoid deadlocking when one competitor draws before the other wakes
 *      from sleep(1), each competitor waits for its own draw cell and both
 *      total cells to be 0 (shm[id] == 0 && shm[2] == 0 && shm[3] == 0).
 *   3. Because both competitors add the same round max every round, both cross
 *      100 on the exact same round and detach/exit after writing their final
 *      total; the manager then removes the shared memory segment.
 *
 * Compile:
 *   gcc -Wall -o ex5a2 ex5a2.c
 *
 * Run:
 *   ./ex5a2 <id: 0 or 1> <seed>
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

const int SHM_CELLS = 4;
const int MAX_DRAW = 10;
const int TARGET_SCORE = 100;
const char FTOK_PATH[] = ".";
const char FTOK_PROJ_ID = '5';

// =========================================================================
// Create or attach to the shared memory segment. Zeroes cells if created.
int *init_shared_memory(void)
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

    return ptr;
}

// =========================================================================
int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <id: 0 or 1> <seed>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int comp_id = atoi(argv[1]);
    if (comp_id != 0 && comp_id != 1) {
        fprintf(stderr, "Error: competitor id must be 0 or 1\n");
        exit(EXIT_FAILURE);
    }

    unsigned int seed = (unsigned int)atoi(argv[2]);
    srand(seed);

    int *shm_ptr = init_shared_memory();

    int my_draw_cell = comp_id;
    int other_draw_cell = 1 - comp_id;
    int my_total_cell = comp_id + 2;
    int total = 0;

    while (1) {
        // Wait for the manager to reset the round (own draw cell and both
        // total cells are 0).
        while (shm_ptr[my_draw_cell] != 0 ||
               shm_ptr[2] != 0 || shm_ptr[3] != 0) {
            sleep(1);
        }

        int drawn = (rand() % MAX_DRAW) + 1;
        shm_ptr[my_draw_cell] = drawn;

        // Wait until the other competitor has also drawn.
        while (shm_ptr[other_draw_cell] == 0) {
            sleep(1);
        }

        int other_drawn = shm_ptr[other_draw_cell];
        int round_max = (drawn > other_drawn) ? drawn : other_drawn;
        total += round_max;
        shm_ptr[my_total_cell] = total;

        if (total > TARGET_SCORE) {
            break;
        }
    }

    if (shmdt(shm_ptr) == -1) {
        perror("shmdt failed");
        exit(EXIT_FAILURE);
    }

    return EXIT_SUCCESS;
}
