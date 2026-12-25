/*
 * Exercise 5 - Shared Memory
 * ===============================================================
 * Written by: Abdelrahman Badrieh, id = <ID>, login = abdelrahmanba
 *
 * Program A - Competitor (ex5a2.c).
 * Receives competitor id (0 or 1) and random seed via argv, connects to
 * the 4-int System V shared-memory segment created with ftok(".", '5'),
 * draws numbers in 1..10 each round, and accumulates max(cell #0, cell #1)
 * into cell #2 (id 0) or cell #3 (id 1) until its total exceeds 100.
 * Waits for its own draw cell and both total cells (#2, #3) to be 0 at
 * the start of each round to avoid deadlock if the other competitor draws
 * first. Both competitors cross 100 on the same round and exit cleanly.
 */

//-----------------------Include Section-----------------------------------
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

//-----------------------Constant Section----------------------------------
#define SHM_CELLS 4
#define MAX_DRAW 10
#define TARGET_SCORE 100
#define FTOK_PATH "."
#define FTOK_PROJ_ID '5'

//-----------------------Prototypes Section--------------------------------
static int *init_shared_memory(void);

//-----------------------Main----------------------------------------------
int main(int argc, char *argv[])
{
    int comp_id;
    unsigned int seed;
    int *shm_ptr;
    int my_draw_cell;
    int other_draw_cell;
    int my_total_cell;
    int total = 0;
    int drawn;
    int other_drawn;
    int round_max;

    //validating command-line arguments
    if (argc != 3)
    {
        fprintf(stderr, "Usage: %s <id: 0 or 1> <seed>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    comp_id = atoi(argv[1]);
    if (comp_id != 0 && comp_id != 1)
    {
        fprintf(stderr, "Error: competitor id must be 0 or 1\n");
        exit(EXIT_FAILURE);
    }

    seed = (unsigned int)atoi(argv[2]);
    srand(seed);

    //creating or attaching to shared memory
    shm_ptr = init_shared_memory();

    my_draw_cell = comp_id;
    other_draw_cell = 1 - comp_id;
    my_total_cell = comp_id + 2;

    //playing rounds until accumulated total passes 100
    while (1)
    {
        //waiting for manager to reset round cells
        while (shm_ptr[my_draw_cell] != 0 ||
               shm_ptr[2] != 0 || shm_ptr[3] != 0)
        {
            sleep(1);
        }

        //drawing a number in 1..10 and writing to own draw cell
        drawn = (rand() % MAX_DRAW) + 1;
        shm_ptr[my_draw_cell] = drawn;

        //waiting for the other competitor to draw
        while (shm_ptr[other_draw_cell] == 0)
        {
            sleep(1);
        }

        //updating accumulated total with max of both draws
        other_drawn = shm_ptr[other_draw_cell];
        round_max = (drawn > other_drawn) ? drawn : other_drawn;
        total += round_max;
        shm_ptr[my_total_cell] = total;

        //exiting once total passes target score
        if (total > TARGET_SCORE)
        {
            break;
        }
    }

    //detaching shared memory
    if (shmdt(shm_ptr) == -1)
    {
        perror("shmdt failed");
        exit(EXIT_FAILURE);
    }

    return EXIT_SUCCESS;
}

//-----------------------Functions-----------------------------------------
static int *init_shared_memory(void)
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

    return ptr;
}
