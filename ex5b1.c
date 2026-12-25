/*
 * Exercise 5 - Shared Memory
 * ===============================================================
 * Written by: Abdelrahman Badrieh, id = <ID>, login = abdelrahmanba
 *
 * Program B - Prime Server (ex5b1.c).
 * Allocates a 3-int System V shared-memory segment using ftok(".", 'p'):
 *   cell #0: 0 = no client, >0 = client PID
 *   cell #1: 0 = idle, 1 = request ready, 2 = prime, 3 = composite
 *   cell #2: integer to test for primality (numbers < 2 are composite)
 * Produces no output during normal operation. Removes any stale segment
 * at startup and frees its shared memory cleanly on SIGINT.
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
#define PRIME_SHM_CELLS 3
#define STATUS_REQUEST 1
#define STATUS_PRIME 2
#define STATUS_COMPOSITE 3
#define FTOK_PATH "."
#define FTOK_PROJ_ID 'p'

static int shm_id = -1;
static int *shm_ptr = NULL;

//-----------------------Prototypes Section--------------------------------
static void handle_sigint(int sig);
static int *create_shared_memory(int *out_shm_id);
static int is_prime(int num);

//-----------------------Main----------------------------------------------
int main(void)
{
    int num;

    //registering SIGINT handler for cleanup
    if (signal(SIGINT, handle_sigint) == SIG_ERR)
    {
        perror("signal failed");
        exit(EXIT_FAILURE);
    }

    //creating and zeroing shared memory segment
    shm_ptr = create_shared_memory(&shm_id);

    //serving primality requests forever
    while (1)
    {
        //waiting for a client to reserve cell #0
        while (shm_ptr[0] == 0)
        {
            sleep(1);
        }

        //serving numbers from current client until cell #0 is zeroed
        while (shm_ptr[0] > 0)
        {
            if (shm_ptr[1] == STATUS_REQUEST)
            {
                num = shm_ptr[2];
                if (is_prime(num))
                {
                    shm_ptr[1] = STATUS_PRIME;
                }
                else
                {
                    shm_ptr[1] = STATUS_COMPOSITE;
                }
            }
            else
            {
                sleep(1);
            }
        }
    }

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

static int *create_shared_memory(int *out_shm_id)
{
    key_t key;
    int id;
    int old_id;
    int *ptr;
    int i;

    //generating System V IPC key
    key = ftok(FTOK_PATH, FTOK_PROJ_ID);
    if (key == -1)
    {
        perror("ftok failed");
        exit(EXIT_FAILURE);
    }

    //creating fresh segment (removing any stale segment first)
    id = shmget(key, PRIME_SHM_CELLS * sizeof(int),
                IPC_CREAT | IPC_EXCL | 0600);
    if (id == -1 && errno == EEXIST)
    {
        old_id = shmget(key, 0, 0600);
        if (old_id != -1)
        {
            if (shmctl(old_id, IPC_RMID, NULL) == -1)
            {
                perror("shmctl IPC_RMID (stale segment) failed");
                exit(EXIT_FAILURE);
            }
        }
        id = shmget(key, PRIME_SHM_CELLS * sizeof(int),
                    IPC_CREAT | IPC_EXCL | 0600);
    }

    if (id == -1)
    {
        perror("shmget failed");
        exit(EXIT_FAILURE);
    }

    //attaching shared memory segment
    ptr = (int *)shmat(id, NULL, 0);
    if (ptr == (int *)-1)
    {
        perror("shmat failed");
        shmctl(id, IPC_RMID, NULL);
        exit(EXIT_FAILURE);
    }

    //zeroing all cells
    for (i = 0; i < PRIME_SHM_CELLS; i++)
    {
        ptr[i] = 0;
    }

    *out_shm_id = id;
    return ptr;
}

static int is_prime(int num)
{
    int i;

    //numbers smaller than 2 are not prime
    if (num < 2)
    {
        return 0;
    }

    //checking divisors up to sqrt(num)
    for (i = 2; i <= num / i; i++)
    {
        if (num % i == 0)
        {
            return 0;
        }
    }

    return 1;
}
