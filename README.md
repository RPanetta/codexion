*This project has been created as part of the 42 curriculum by rpanetta.*

# Codexion

## Description

Codexion is a concurrency simulation written in C with POSIX threads.

Several coders sit in a circle. Between each pair of coders there is one USB dongle, so there are **as many dongles as coders**. To compile, a coder needs **two dongles at the same time** (the left one and the right one). Each coder repeats the same cycle:

```
compile  ->  debug  ->  refactor  ->  compile  ->  ...
```

If a coder waits too long between the start of one compile and the start of the next, the coder **burns out** and the simulation stops. The simulation also stops when every coder has compiled at least `number_of_compiles_required` times.

The goal of the project is to share the dongles in a safe and fair way:

- no two coders use the same dongle at the same time,
- no deadlock (everybody waiting forever),
- no starvation (one coder never gets dongles),
- the burnout message is printed on time (less than 10 ms late),
- the log lines never get mixed.

### Program arguments

```
./codexion number_of_coders time_to_burnout time_to_compile time_to_debug \
           time_to_refactor number_of_compiles_required dongle_cooldown scheduler
```

| Argument | Meaning |
|---|---|
| `number_of_coders` | Number of coders (and of dongles). Must be greater than 0. |
| `time_to_burnout` | Milliseconds allowed between the start of two compiles (or the start of the simulation and the first compile). |
| `time_to_compile` | Milliseconds spent compiling (two dongles held). |
| `time_to_debug` | Milliseconds spent debugging. |
| `time_to_refactor` | Milliseconds spent refactoring. |
| `number_of_compiles_required` | The simulation stops when all coders reached this number of compiles. |
| `dongle_cooldown` | Milliseconds a dongle is unavailable after it was released. |
| `scheduler` | `fifo` (first come, first served) or `edf` (earliest deadline first). |

All arguments are required. Negative numbers, text, numbers too big for an `int`, and any scheduler other than `fifo` or `edf` are rejected with an error message on `stderr`.

### Log format

```
<timestamp_in_ms> <coder_number> has taken a dongle
<timestamp_in_ms> <coder_number> is compiling
<timestamp_in_ms> <coder_number> is debugging
<timestamp_in_ms> <coder_number> is refactoring
<timestamp_in_ms> <coder_number> burned out
```

Example (`./codexion 4 310 200 100 100 5 0 fifo`):

```
1 1 has taken a dongle
1 1 has taken a dongle
1 1 is compiling
201 1 is debugging
201 2 has taken a dongle
201 2 has taken a dongle
201 2 is compiling
301 1 is refactoring
310 3 burned out
```

## Instructions

### Compile

```bash
make        # builds ./codexion  (cc -Wall -Wextra -Werror -pthread)
make clean  # removes object files
make fclean # removes object files and the program
make re     # fclean + make
```

### Run

```bash
./codexion 5 800 200 200 200 3 0 edf     # simulation that ends with all compiles done
./codexion 4 310 200 100 100 5 0 fifo    # simulation that ends with a burnout
./codexion 1 800 200 200 200 3 0 fifo    # one coder: takes one dongle, then burns out
```

### Project files

| File | What it does |
|---|---|
| `main.c` | Checks arguments, calls init, run and cleanup. |
| `parse.c` | Converts the arguments to numbers (`parse_number`, `parse_config`). |
| `validate_scheduler.c` | Accepts only `fifo` or `edf`. |
| `errors.c` | `print_error`: writes `Error: ...` on `stderr`. |
| `init.c` | Allocates memory, creates mutexes and condition variable, sets starting values. |
| `run.c` | Sets the start time, creates and joins the coder threads and the monitor thread. |
| `coder.c` | The routine of each coder thread (acquire, compile, release, debug, refactor). |
| `monitor.c` | The monitor thread: checks burnout and "all compiled". |
| `dongles.c` | `acquire_dongles` and `release_dongles` (the waiting logic). |
| `dongle_scheduler.c` | Chooses which waiting coder gets dongles (`pop_ready_coder`, `assign_ready_dongles`). |
| `dongle_utils.c` | Right dongle index, "is the dongle ready?", next cooldown end. |
| `heap.c`, `heap_utils.c` | Our own priority queue (min-heap). |
| `state.c` | The stop flag (`is_simulation_stopped`, `stop_simulation`). |
| `log.c` | Thread-safe printing (`print_status`, `print_burnout`). |
| `time_utils.c` | Current time, elapsed time, `sleep_ms`. |
| `cleanup.c` | Destroys mutexes and frees memory. |
| `codexion.h` | Structures and prototypes. |

### How the program works (short version)

1. `main` checks the 8 arguments.
2. `init_simulation` reserves memory and creates the mutexes.
3. `run_simulation` saves the start time, creates **one thread per coder** and **one monitor thread**.
4. Every coder thread repeats: ask for two dongles -> compile -> give dongles back -> debug -> refactor.
5. The monitor thread checks every 0.5 ms if somebody burned out or if everybody finished.
6. When the simulation stops, all threads end, `pthread_join` waits for them, and `destroy_simulation` cleans everything.

## Blocking cases handled

### Deadlock prevention (Coffman's conditions)

A deadlock needs four conditions at the same time. We break the **hold and wait** condition:

- A coder **never holds one dongle while waiting for the other**.
- `assign_ready_dongles` gives the two dongles **together or not at all**. It only gives them when `are_dongles_ready` says that both are free and out of cooldown.

Example: coders 1 and 2 are neighbours and share a dongle. Coder 1 can never take its left dongle and wait for the shared one while coder 2 does the same. Either a coder gets the pair, or it waits with empty hands.

### Starvation prevention

- Waiting coders are stored in a **min-heap** (our own priority queue).
- With `fifo` the key is a ticket number that grows by one for each request (`next_ticket`).
- With `edf` the key is the deadline: `last_compile_start + time_to_burnout`. The coder closest to burnout goes first.
- If two keys are equal, the **smaller coder id goes first**. This makes the result always the same.
- **Reservation of dongles:** in `pop_ready_coder`, when a coder with higher priority is not ready yet, its two dongles are marked in `dongle_reserved`. A coder with lower priority **cannot take them**, even if they are free right now. Without this rule, a coder with low priority could steal a dongle again and again and the important coder would wait forever.

Example: coder A (urgent) waits for dongles 2 and 3. Dongle 2 is free but dongle 3 is still in cooldown. Coder B also needs dongle 2. B must wait, because dongle 2 is reserved for A.

### Cooldown handling

- When a coder releases the dongles, each dongle gets `available_at = now + dongle_cooldown`.
- A dongle is ready only if `is_taken == 0` **and** the current time is at least `available_at`.
- If nobody can take dongles because of cooldown, `wait_for_change` computes the **earliest cooldown end** (`get_next_cooldown_end`) and sleeps with `pthread_cond_timedwait` until that moment. So coders do not waste CPU with a busy loop and they wake up at the right time.

### Precise burnout detection

- A separate **monitor thread** runs the loop and sleeps only 500 microseconds between checks, so the burnout message is printed far under the 10 ms limit.
- A coder burned out when `now - last_compile_start >= time_to_burnout`.
- `last_compile_start` starts as the simulation start time, so the first compile is also controlled.
- The monitor checks "everybody finished" **first** and burnout **second**. If both happen at the same time, the simulation ends normally.
- `stop_simulation` returns `1` only for the thread that really changed the flag from 0 to 1. Only that thread prints `burned out`, so the message appears **at most once**.

### One coder only

With one coder there is one dongle and a coder needs two. `lone_coder_routine` prints `has taken a dongle` and ends. The monitor then detects the burnout after `time_to_burnout`.

### Log serialization

- All printing goes through `print_status` / `print_burnout`, protected by `log_mutex`. Two messages never mix on one line.
- `print_status` checks the stop flag **inside** the `log_mutex`. So after the simulation stops, normal messages are not printed.
- `print_burnout` ignores the stop flag, because the burnout message must be printed even if the simulation is already marked as stopped. Since it also needs `log_mutex`, it always comes **after** any message that was already being printed, so `burned out` is the last line.

### Clean stop

- `should_stop` is a flag protected by `stop_mutex`.
- `sleep_ms` checks this flag every 0.5 ms, so coders that are compiling, debugging or refactoring stop quickly.
- Coders that are waiting for dongles are sleeping in a condition variable. `stop_simulation` calls `pthread_cond_broadcast` to wake them, and they leave the waiting loop.

### Memory and thread creation errors

- If a `malloc` or a mutex initialization fails, `init.c` undoes only what was already created and returns an error.
- If a thread cannot be created, `abort_simulation` stops the simulation and joins only the threads that exist.
- At the end, `destroy_simulation` destroys all mutexes and the condition variable, then frees the memory (no leaks).

## Thread synchronization mechanisms

### Primitives used

| Primitive | Where | What it protects |
|---|---|---|
| `pthread_mutex_t dongle_mutex` | `t_simulation` | The state of **all dongles** (`is_taken`, `available_at`), the waiting heap, `next_ticket`, `dongle_reserved`, and each coder's `has_dongles`. |
| `pthread_cond_t dongle_condition` | `t_simulation` | The waiting of coders until dongles may be ready. Always used together with `dongle_mutex`. |
| `pthread_mutex_t stop_mutex` | `t_simulation` | The flag `should_stop`. |
| `pthread_mutex_t log_mutex` | `t_simulation` | The output (`printf`). |
| `pthread_mutex_t data_mutex` | each `t_coder` | `last_compile_start` and `compile_count` of that coder. |

Design choice: one mutex (`dongle_mutex`) protects the state of all dongles together. This makes the "take two dongles at once" decision simple and safe, because nobody can change a dongle while we look at both of them.

### How a coder gets dongles (`acquire_dongles`)

1. Lock `dongle_mutex`.
2. Create a request (key + coder id) and push it in the heap.
3. Try to give dongles to ready coders (`assign_ready_dongles`). The coder may get them immediately.
4. **While** the coder has no dongles and the simulation is running: wait with `wait_for_change` (`pthread_cond_wait` or `pthread_cond_timedwait`), then try again.
5. Save `has_dongles` in a local variable, unlock, and return it. `1` = got dongles, `0` = simulation stopped.

The wait is always inside a `while` loop that checks the real condition again.

### How a coder gives dongles back (`release_dongles`)

Under `dongle_mutex`: set `is_taken = 0`, set the cooldown time for both dongles, set `has_dongles = 0`, try to assign dongles to waiting coders, and call `pthread_cond_broadcast` so the waiting coders check again.

### Examples of race conditions prevented

| Possible problem | How it is prevented |
|---|---|
| Two neighbours take the same dongle at the same time. | Dongles are only changed inside `assign_ready_dongles` and `release_dongles`, always with `dongle_mutex` locked, and the pair is checked and taken in one step. |
| The monitor reads `last_compile_start` while the coder is writing it. | The coder writes it with `data_mutex` locked (`compile_phase`); the monitor reads it with the same mutex (`has_coder_burned_out`). The same is done for `compile_count`. |
| A coder checks the stop flag, then the monitor sets it, and the coder sleeps forever (lost wake-up). | The coder checks the flag while holding `dongle_mutex`, and `pthread_cond_wait` unlocks the mutex and sleeps in one atomic step. `stop_simulation` takes `dongle_mutex` before `pthread_cond_broadcast`, so the broadcast can only happen after the coder is really sleeping, or before it checks the flag. |
| Two threads print at the same time. | `log_mutex` around every `printf`. |
| Two threads both think they stopped the simulation (double `burned out`). | `stop_simulation` changes the flag inside `stop_mutex` and returns `1` only to the first one. |

### Communication between coders and the monitor

- **Coders -> monitor:** coders publish their progress in `last_compile_start` and `compile_count`, protected by `data_mutex`. The monitor only reads them.
- **Monitor -> coders:** the monitor calls `stop_simulation`. It sets `should_stop` (with `stop_mutex`) and wakes all sleeping coders (`pthread_cond_broadcast`). Coders read the flag with `is_simulation_stopped`.

### Lock order (no circular waiting between mutexes)

- `dongle_mutex` -> `stop_mutex` (when a waiting coder checks the stop flag).
- `log_mutex` -> `stop_mutex` (inside `print_status`).
- `stop_simulation` takes `stop_mutex`, **releases it**, and only then takes `dongle_mutex`.
- `data_mutex` is never locked together with another mutex.

No thread locks two mutexes in opposite orders, so the mutexes themselves cannot deadlock.

## Resources

### Official documentation

- The Open Group, POSIX.1-2024: `pthread_cond_timedwait` / `pthread_cond_wait` — https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_cond_timedwait.html
- The Open Group, POSIX.1-2024, same site for the other functions used: `pthread_create`, `pthread_join`, `pthread_mutex_lock`, `pthread_cond_broadcast`, `gettimeofday` — https://pubs.opengroup.org/onlinepubs/9799919799/
- Linux man-pages: `pthreads(7)` — https://man7.org/linux/man-pages/man7/pthreads.7.html
- Linux man-pages: `gettimeofday(2)` and `usleep(3)` — https://man7.org/linux/man-pages/

### How AI was used

AI was used as a **learning and review helper**:

- To explain concepts: threads, mutexes, condition variables, deadlock, starvation, and the EDF and FIFO policies.
- Review of the code, test ideas, and detection of possible problems.
- To help write and organize this `README.md`.