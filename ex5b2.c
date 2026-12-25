/*
 * Exercise 5 - Shared Memory
 * ===============================================================
 * Written by: Abdelrahman Badrieh, id = <ID>, login = abdelrahmanba
 *
 * Program B - Arithmetic Server (ex5b2.c).
 * Allocates a 6-int System V shared-memory segment using ftok(".", 'a'):
 *   cell #0: 0 = no client, >0 = client PID
 *   cell #1: operation ASCII ('+', '-', '*', '/', or 'e' for END)
 *   cell #2: integer operand
 *   cell #3: unused (kept 0 to preserve spec cell numbering)
 *   cell #4: 1 = operation ready, 0 = read by server
 *   cell #5: final integer result written on END ('e')
 * Starts each exercise at result = 0 (front end sends first number with
 * '+'). Produces no output during normal operation. Removes any stale
 * segment at startup and frees its shared memory cleanly on SIGINT.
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
#define ARITH_SHM_CELLS 6
#define OP_END 'e'
#define FTOK_PATH "."
#define FTOK_PROJ_ID 'a'

static int shm_id = -1;
static int *shm_ptr = NULL;

//-----------------------Prototypes Section--------------------------------
static void handle_sigint(int sig);
static int *create_shared_memory(int *out_shm_id);

//-----------------------Main----------------------------------------------
int main(void)
{
    int result;
    int op;
    int val;

    //registering SIGINT handler for cleanup
    if (signal(SIGINT, handle_sigint) == SIG_ERR)
    {
        perror("signal failed");
        exit(EXIT_FAILURE);
    }

    //creating and zeroing shared memory segment
    shm_ptr = create_shared_memory(&shm_id);

    //serving arithmetic exercises forever
    while (1)
    {
        //waiting for a client to reserve cell #0
        while (shm_ptr[0] == 0)
        {
            sleep(1);
        }

        //evaluating operations step by step until END
        result = 0;
        while (shm_ptr[0] > 0)
        {
            if (shm_ptr[4] == 1)
            {
                op = shm_ptr[1];
                val = shm_ptr[2];

                //writing final result on END and resetting for next exercise
                if (op == OP_END)
                {
                    shm_ptr[5] = result;
                    shm_ptr[4] = 0;
                    break;
                }

                //applying operation to accumulated result
                if (op == '+')
                {
                    result += val;
                }
                else if (op == '-')
                {
                    result -= val;
                }
                else if (op == '*')
                {
                    result *= val;
                }
                else if (op == '/')
                {
                    result /= val;
                }

                //acknowledging operation read
                shm_ptr[4] = 0;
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
    id = shmget(key, ARITH_SHM_CELLS * sizeof(int),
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
        id = shmget(key, ARITH_SHM_CELLS * sizeof(int),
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
    for (i = 0; i < ARITH_SHM_CELLS; i++)
    {
        ptr[i] = 0;
    }

    *out_shm_id = id;
    return ptr;
}
