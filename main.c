/* main.c - loads the building and crew, runs the drill (sequential or threaded), prints results. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "defs.h"

/* Sequential drill: each round, the ghost takes a turn, then each hunter in crew order. */
static void run_sequential(struct Building* building, struct Ghost* ghost)
{
    bool anyone_left = true;
    while (anyone_left) {
        anyone_left = false;
        if (!ghost_is_done(ghost)) { /* PARTNER: ghost API */
            ghost_turn(ghost);
            anyone_left = true;
        }
        for (int i = 0; i < building->hunter_count; i++) {
            if (!hunter_is_done(building->hunters[i])) {
                hunter_turn(building->hunters[i]);
                anyone_left = true;
            }
        }
    }
}

/* Starts one thread in slot *started and counts it; returns C_OK or C_ERR_ALLOC. */
static int spawn(pthread_t* threads, int* started, void* (*fn)(void*), void* arg)
{
    if (pthread_create(&threads[*started], NULL, fn, arg) != 0)
        return C_ERR_ALLOC;
    (*started)++;
    return C_OK;
}

/* Threaded drill: one thread for the ghost and one per hunter, all joined before returning. */
static int run_threaded(struct Building* building, struct Ghost* ghost)
{
    pthread_t* threads = malloc((size_t)(building->hunter_count + 1) * sizeof(*threads));
    if (threads == NULL)
        return C_ERR_ALLOC;

    int started = 0;
    int status = spawn(threads, &started, ghost_thread, ghost); /* PARTNER: ghost API */
    for (int i = 0; i < building->hunter_count && status == C_OK; i++)
        status = spawn(threads, &started, hunter_thread, building->hunters[i]);

    for (int i = 0; i < started; i++)
        pthread_join(threads[i], NULL);

    free(threads);
    return status;
}

int main(int argc, char* argv[])
{
    struct Config config;
    if (tools_parse_args(argc, argv, &config) != C_OK)
        return 1;

    struct Building building;
    int status = building_load(&building, config.building);
    if (status != C_OK) { /* building_load cleans up after itself on failure (B2) */
        fprintf(stderr, "%s: %s\n", config.building, c_strerror(status));
        return 1;
    }

    struct Ghost ghost; /* PARTNER: struct Ghost and ghost_place() */
    bool ghost_placed = false;

    status = hunters_load(&building, config.crew, config.fear_max);
    if (status == C_OK) {
        status = ghost_place(&ghost, &building);
        ghost_placed = (status == C_OK);
    }
    if (status == C_OK)
        status = hunters_place_all(&building);

    if (status == C_OK) {
        if (config.threaded)
            status = run_threaded(&building, &ghost);
        else
            run_sequential(&building, &ghost);
    }

    if (status == C_OK)
        results_print(&building, ghost.type); /* PARTNER: the field holding the ghost's type */
    else
        fprintf(stderr, "error: %s\n", c_strerror(status));

    if (ghost_placed)
        ghost_cleanup(&ghost); /* PARTNER: closes the ghost's recorder */
    building_cleanup(&building);
    return status == C_OK ? 0 : 1;
}
