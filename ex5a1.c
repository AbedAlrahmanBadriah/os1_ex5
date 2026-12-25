/*
 * Exercise 5 - Shared Memory
 * ===============================================================
 * Written by: Abdelrahman Badrieh, id = <ID>, login = abdelrahmanba
 *
 * Program A - Progress Manager (ex5a1.c).
 * Coordinates two competitor processes (ex5a2) over a 4-int System V
 * shared-memory segment created with ftok(".", '5'):
 *   cell #0 / #1: value drawn by competitor #0 / #1 (1..10), 0 at start
 *   cell #2 / #3: accumulated total of competitor #0 / #1 after adding
 *                 max(cell #0, cell #1) each round (resolves spec's
 *                 "cell #3 or #4" typo), 0 at round start.
 * When all four cells are > 0, checks if both totals (#2 and #3) exceed
 * 100; if so, frees the shared memory and exits, else resets all cells
 * to 0 for the next round. Also frees the segment on SIGINT.
 */

//-----------------------Include Section-----------------------------------
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

//-----------------------Constant Section----------------------------------
#define SHM_CELLS 4
#define TARGET_SCORE 100
#define FTOK_PATH "."
#define FTOK_PROJ_ID '5'

static int shm_id = -1;
static int *shm_ptr = NULL;

//-----------------------Prototypes Section--------------------------------
static void handle_sigint(int sig);
static int *init_shared_memory(int *out_shm_id);

//-----------------------Main----------------------------------------------
int main(void)
{
    int round = 0;

    //registering SIGINT handler for cleanup
    if (signal(SIGINT, handle_sigint) == SIG_ERR)
    {
        perror("signal failed");
        exit(EXIT_FAILURE);
    }

    //creating or attaching to shared memory
    shm_ptr = init_shared_memory(&shm_id);

    //managing rounds until both competitors pass 100
    while (1)
    {
        //waiting for all four cells to become non-zero
        while (shm_ptr[0] == 0 || shm_ptr[1] == 0 ||
               shm_ptr[2] == 0 || shm_ptr[3] == 0)
        {
            sleep(1);
        }

        //printing round summary
        round++;
        printf("Round %d: comp0 drew %d (total=%d), comp1 drew %d (total=%d)\n",
               round, shm_ptr[0], shm_ptr[2], shm_ptr[1], shm_ptr[3]);
        fflush(stdout);

        //checking if both competitors passed the target score
        if (shm_ptr[2] > TARGET_SCORE && shm_ptr[3] > TARGET_SCORE)
        {
            printf("Manager: both competitors passed %d. Cleaning up and exiting.\n",
                   TARGET_SCORE);
            fflush(stdout);
            break;
        }

        //resetting cells to 0 (draw cells first, total cells last)
        shm_ptr[0] = 0;
        shm_ptr[1] = 0;
        shm_ptr[2] = 0;
        shm_ptr[3] = 0;
    }

    //detaching and removing shared memory
    if (shmdt(shm_ptr) == -1)
    {
        perror("shmdt failed");
        exit(EXIT_FAILURE);
    }
    shm_ptr = NULL;

    if (shmctl(shm_id, IPC_RMID, NULL) == -1)
    {
        perror("shmctl IPC_RMID failed");
        exit(EXIT_FAILURE);
    }
    shm_id = -1;

    return EXIT_SUCCESS;
}

//-----------------------Functions-----------------------------------------
static void handle_sigint(int sig)
{
    (void)sig;

    //detaching and removing shared memory on interrupt
    if (shm_ptr != NULL && shm_ptr != (int *)-1)
    {
        shmdt(shm_ptr);
    }
    if (shm_id != -1)
    {
        shmctl(shm_id, IPC_RMID, NULL);
    }
    exit(EXIT_SUCCESS);
}

static int *init_shared_memory(int *out_shm_id)
{
    key_t key;
    int created = 0;
    int id;
    int *ptr;
    int i;

    //generating System V IPC key
    key = ftok(FTOK_PATH, FTOK_PROJ_ID);
    if (key == -1)
    {
        perror("ftok failed");
        exit(EXIT_FAILURE);
    }

    //creating shared memory or attaching if already created
    id = shmget(key, SHM_CELLS * sizeof(int), IPC_CREAT | IPC_EXCL | 0600);
    if (id == -1)
    {
        if (errno == EEXIST)
        {
            id = shmget(key, SHM_CELLS * sizeof(int), 0600);
            if (id == -1)
            {
                perror("shmget (attach) failed");
                exit(EXIT_FAILURE);
            }
        }
        else
        {
            perror("shmget (create) failed");
            exit(EXIT_FAILURE);
        }
    }
    else
    {
        created = 1;
    }

    //attaching shared memory segment
    ptr = (int *)shmat(id, NULL, 0);
    if (ptr == (int *)-1)
    {
        perror("shmat failed");
        exit(EXIT_FAILURE);
    }

    //zeroing cells if this process created the segment
    if (created)
    {
        for (i = 0; i < SHM_CELLS; i++)
        {
            ptr[i] = 0;
        }
    }

    *out_shm_id = id;
    return ptr;
}
