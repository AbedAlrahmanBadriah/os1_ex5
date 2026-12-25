# OS1 Exercise #5 — System V Shared Memory

Five C programs implementing Exercise #5 using System V shared memory (`ftok`, `shmget`, `shmat`, `shmdt`, `shmctl`) and `sleep(1)` polling.

## Files

- `ex5a1.c` — **Program A: Progress Manager.** Creates/attaches a 4-int shared-memory segment (`ftok(".", '5')`), resets rounds once all 4 cells are non-zero, and frees the segment once both competitors' totals exceed 100 (or on `SIGINT`).
- `ex5a2.c` — **Program A: Competitor.** Takes `<id: 0|1>` and `<seed>` via `argv`, draws random numbers in `1..10`, accumulates `max(cell #0, cell #1)` each round into cell `#2`/`#3`, and exits once its total passes 100.
- `ex5b1.c` — **Program B: Prime Server.** Creates a 3-int shared-memory segment (`ftok(".", 'p')`), checks primality silently (`2` = prime, `3` = composite in cell `#1`), and frees its segment on `SIGINT`.
- `ex5b2.c` — **Program B: Arithmetic Server.** Creates a 6-int shared-memory segment (`ftok(".", 'a')`), evaluates left-to-right integer arithmetic silently, writes the final result into cell `#5` on END (`'e'`), and frees its segment on `SIGINT`.
- `ex5b3.c` — **Program B: Front-End Client.** Attaches to both servers, accepts `p <nums...> 0`, `a <expr>`, and `e`, and prints all output (`1` = prime, `0` = composite; integer result for arithmetic).

## Compile

```bash
gcc -Wall -o ex5a1 ex5a1.c
gcc -Wall -o ex5a2 ex5a2.c
gcc -Wall -o ex5b1 ex5b1.c
gcc -Wall -o ex5b2 ex5b2.c
gcc -Wall -o ex5b3 ex5b3.c
```

## Run

### Program A

Run all three processes in the same directory (since `ftok(".", '5')` uses `"."`). Any start order is supported; typically start the manager first:

```bash
./ex5a1 &
./ex5a2 0 12345 &
./ex5a2 1 67890 &
wait
```

### Program B

Start both servers first (in the same directory, since `ftok(".", 'p')` and `ftok(".", 'a')` use `"."`), then run the front end:

```bash
./ex5b1 &
./ex5b2 &
./ex5b3
```

When finished, stop the servers with `Ctrl+C` (if in separate terminals) or `kill -INT <pid>`.

### Sample Program B Session

Input:
```text
p 2 3 4 17 100 0
a 3 + 4 * 2
a 100 / 5 - 3
e
```

Expected output:
```text
1 1 0 1 0
14
17
```

## Cleaning Up Leftover Shared Memory

If a process is killed with `SIGKILL` (`kill -9`) and leaves a shared-memory segment behind, inspect and remove it with:

```bash
ipcs -m
ipcrm -m <shmid>
```

## Spec Interpretations

- **Program A cells `#2`/`#3`:** The spec mentions "cell #3 or #4" despite allocating 4 cells (`#0`–`#3`); competitor 0 uses cell `#2` and competitor 1 uses cell `#3`. Each competitor writes its running total (`total += max(cell #0, cell #1)`) into its cell `#2`/`#3`, and the game ends when both `cell #2 > 100` and `cell #3 > 100`.
- **Program A round-start wait:** Waiting for all four cells to be `0` simultaneously deadlocks as soon as one competitor draws before the other wakes from `sleep(1)`. Each competitor `id` waits for `cell[id] == 0 && cell[2] == 0 && cell[3] == 0`, while the manager resets draw cells before total cells.
- **Program B arithmetic cells:** 6 integers (`#0`–`#5`) are allocated with cell `#3` left unused (`0`) to preserve the exact numbering from the spec (`#0`, `#1`, `#2`, `#4`, `#5`).
- **Program B arithmetic initial value & END:** The server starts each exercise with `result = 0`; the front end sends the first operand with `'+'` (`0 + first = first`), then each `(op, operand)` pair left-to-right (integer division, spaces optional, negative numbers supported), and signals END with `'e'` in cell `#1` and `1` in cell `#4`.
- **Program B primality codes & edge cases:** Server writes `2` (prime) / `3` (composite) into cell `#1`; front end prints `1` (prime) / `0` (composite). Numbers `< 2` (such as `0`, `1`, or negative integers) are treated as composite (`0`). Note that `0` in `p` input marks the end of the series.
- **Stale segments on restart:** `ex5b1` and `ex5b2` remove and recreate any stale segment left over from a crashed run; `ex5b3` attaches without `IPC_CREAT` and exits with an error if a server is not running.
