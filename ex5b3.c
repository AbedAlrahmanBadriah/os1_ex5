/*
 * Exercise 5 - Shared Memory
 * ===============================================================
 * Written by: Abdelrahman Badrieh, id = <ID>, login = abdelrahmanba
 *
 * Program B - Front-End Client (ex5b3.c).
 * Attaches to the existing System V shared-memory segments of the prime
 * server (ex5b1, ftok(".", 'p')) and arithmetic server (ex5b2,
 * ftok(".", 'a')). Reads user commands in a loop:
 *   p <n1> <n2> ... 0 : prints 1 (prime) or 0 (composite) for each number
 *                       until 0 terminates the list (server writes 2/3).
 *   a <expression>    : sends first number as '+' and each (op, operand)
 *                       left-to-right, then 'e' (END), and prints cell #5.
 *   e                 : detaches and exits.
 */

//-----------------------Include Section-----------------------------------
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

//-----------------------Constant Section----------------------------------
#define PRIME_SHM_CELLS 3
#define ARITH_SHM_CELLS 6
#define STATUS_REQUEST 1
#define STATUS_PRIME 2
#define STATUS_COMPOSITE 3
#define OP_END 'e'
#define FTOK_PATH "."
#define PRIME_PROJ_ID 'p'
#define ARITH_PROJ_ID 'a'
#define MAX_LINE 1024

//-----------------------Prototypes Section--------------------------------
static int *attach_server_shm(char proj_id, int num_cells,
                              const char *server_name);
static void handle_prime_command(int *prime_shm);
static void send_arith_step(int *arith_shm, int op, int val);
static void handle_arith_command(int *arith_shm);

//-----------------------Main----------------------------------------------
int main(void)
{
    int *prime_shm;
    int *arith_shm;
    char cmd;

    //attaching to both servers' shared memory segments
    prime_shm = attach_server_shm(PRIME_PROJ_ID, PRIME_SHM_CELLS,
                                  "prime server (ex5b1)");
    arith_shm = attach_server_shm(ARITH_PROJ_ID, ARITH_SHM_CELLS,
                                  "arithmetic server (ex5b2)");

    //reading and dispatching user commands
    while (scanf(" %c", &cmd) == 1)
    {
        if (cmd == 'e')
        {
            break;
        }
        else if (cmd == 'p')
        {
            handle_prime_command(prime_shm);
        }
        else if (cmd == 'a')
        {
            handle_arith_command(arith_shm);
        }
    }

    //detaching both shared memory segments
    if (shmdt(prime_shm) == -1)
    {
        perror("shmdt (prime) failed");
        exit(EXIT_FAILURE);
    }
    if (shmdt(arith_shm) == -1)
    {
        perror("shmdt (arith) failed");
        exit(EXIT_FAILURE);
    }

    return EXIT_SUCCESS;
}

//-----------------------Functions-----------------------------------------
static int *attach_server_shm(char proj_id, int num_cells,
                              const char *server_name)
{
    key_t key;
    int id;
    int *ptr;

    //generating System V IPC key
    key = ftok(FTOK_PATH, proj_id);
    if (key == -1)
    {
        perror("ftok failed");
        exit(EXIT_FAILURE);
    }

    //connecting to existing shared memory segment
    id = shmget(key, num_cells * sizeof(int), 0600);
    if (id == -1)
    {
        fprintf(stderr, "Error: cannot connect to %s (make sure it is running)\n",
                server_name);
        perror("shmget failed");
        exit(EXIT_FAILURE);
    }

    //attaching shared memory segment
    ptr = (int *)shmat(id, NULL, 0);
    if (ptr == (int *)-1)
    {
        perror("shmat failed");
        exit(EXIT_FAILURE);
    }

    return ptr;
}

static void handle_prime_command(int *prime_shm)
{
    int num;
    int first = 1;

    //waiting for prime server to become free
    while (prime_shm[0] != 0)
    {
        sleep(1);
    }

    //reserving prime server with client PID
    prime_shm[1] = 0;
    prime_shm[2] = 0;
    prime_shm[0] = (int)getpid();

    //sending each number until 0 marks end of series
    while (scanf("%d", &num) == 1 && num != 0)
    {
        prime_shm[2] = num;
        prime_shm[1] = STATUS_REQUEST;

        //waiting for server answer (2 = prime, 3 = composite)
        while (prime_shm[1] != STATUS_PRIME &&
               prime_shm[1] != STATUS_COMPOSITE)
        {
            sleep(1);
        }

        //printing 1 for prime or 0 for composite
        if (!first)
        {
            printf(" ");
        }
        printf("%d", (prime_shm[1] == STATUS_PRIME) ? 1 : 0);
        first = 0;
    }

    printf("\n");
    fflush(stdout);

    //releasing prime server (zeroing status before PID)
    prime_shm[1] = 0;
    prime_shm[2] = 0;
    prime_shm[0] = 0;
}

static void send_arith_step(int *arith_shm, int op, int val)
{
    //placing operation and operand and signaling server
    arith_shm[1] = op;
    arith_shm[2] = val;
    arith_shm[4] = 1;

    //waiting for server to read step
    while (arith_shm[4] != 0)
    {
        sleep(1);
    }
}

static void handle_arith_command(int *arith_shm)
{
    char line[MAX_LINE];
    char *p;
    char *end = NULL;
    int first_num;
    int operand;
    char op;
    int result;
    int i;

    //reading arithmetic expression to end of line
    if (fgets(line, sizeof(line), stdin) == NULL)
    {
        return;
    }

    //skipping leading whitespace
    p = line;
    while (*p == ' ' || *p == '\t')
    {
        p++;
    }
    if (*p == '\0' || *p == '\n' || *p == '\r')
    {
        return;
    }

    //parsing first number
    first_num = (int)strtol(p, &end, 10);
    if (end == p)
    {
        return;
    }
    p = end;

    //waiting for arithmetic server to become free
    while (arith_shm[0] != 0)
    {
        sleep(1);
    }

    //reserving arithmetic server with client PID
    for (i = 1; i < ARITH_SHM_CELLS; i++)
    {
        arith_shm[i] = 0;
    }
    arith_shm[0] = (int)getpid();

    //sending first number as '+' so server starts from 0 + first_num
    send_arith_step(arith_shm, '+', first_num);

    //parsing and sending each remaining (operator, operand) pair
    while (1)
    {
        while (*p == ' ' || *p == '\t')
        {
            p++;
        }
        if (*p == '\0' || *p == '\n' || *p == '\r')
        {
            break;
        }

        op = *p;
        if (op != '+' && op != '-' && op != '*' && op != '/')
        {
            break;
        }
        p++;

        while (*p == ' ' || *p == '\t')
        {
            p++;
        }

        operand = (int)strtol(p, &end, 10);
        if (end == p)
        {
            break;
        }
        p = end;

        send_arith_step(arith_shm, (int)op, operand);
    }

    //signaling END and reading final result from cell #5
    send_arith_step(arith_shm, (int)OP_END, 0);
    result = arith_shm[5];

    //zeroing cells and releasing cell #0 last
    for (i = 1; i < ARITH_SHM_CELLS; i++)
    {
        arith_shm[i] = 0;
    }
    arith_shm[0] = 0;

    //printing final result
    printf("%d\n", result);
    fflush(stdout);
}
