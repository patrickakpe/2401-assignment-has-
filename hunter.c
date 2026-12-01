/* hunter.c - hunters: crew loading, the growable hunter array, the hunter's turn, and results. */
#include <stdlib.h>
#include <string.h>

#include "defs.h"

/* ---- Creation and the growable array ---- */

struct Hunter* hunter_create(const char* name, int index, int fear_max)
{
    struct Hunter* hunter = calloc(1, sizeof(*hunter));
    if (hunter == NULL)
        return NULL;
    memcpy(hunter->name, name, HUNTER_NAME_LEN);
    hunter->name[HUNTER_NAME_LEN - 1] = '\0';
    hunter->index = index;
    hunter->fear_max = fear_max;
    hunter->turns_left = HUNTER_MAX_TURNS;
    hunter->device = EV_NONE;
    hunter->exit_reason = EXIT_NONE;
    return hunter;
}

void hunter_destroy(struct Hunter* hunter)
{
    if (hunter == NULL)
        return;
    recorder_close(&hunter->recorder);
    trail_clear(&hunter->trail);
    free(hunter);
}

int hunters_append(struct Building* building, struct Hunter* hunter)
{
    if (building->hunter_count == building->hunter_capacity) {
        int new_capacity = building->hunter_capacity == 0 ? HUNTER_INITIAL_CAPACITY
                                                          : building->hunter_capacity * 2;
        struct Hunter** bigger = malloc((size_t)new_capacity * sizeof(*bigger));
        if (bigger == NULL)
            return C_ERR_ALLOC;
        for (int i = 0; i < building->hunter_count; i++)
            bigger[i] = building->hunters[i];
        free(building->hunters);
        building->hunters = bigger;
        building->hunter_capacity = new_capacity;
    }
    building->hunters[building->hunter_count++] = hunter;
    return C_OK;
}

int hunters_load(struct Building* building, const char* path, int fear_max)
{
    FILE* file = fopen(path, "rb");
    if (file == NULL)
        return C_ERR_IO;

    char   name[HUNTER_NAME_LEN];
    size_t got;
    int    status = C_OK;
    while ((got = fread(name, 1, sizeof(name), file)) == sizeof(name)) {
        struct Hunter* hunter = hunter_create(name, building->hunter_count, fear_max);
        if (hunter == NULL) {
            status = C_ERR_ALLOC;
            break;
        }
        status = hunters_append(building, hunter);
        if (status != C_OK) {
            hunter_destroy(hunter);
            break;
        }
    }
    if (status == C_OK && ferror(file))
        status = C_ERR_IO;
    else if (status == C_OK && got != 0)
        status = C_ERR_BAD_INPUT; /* a name record that ends too soon */

    fclose(file);
    return status; /* on failure the caller's building_cleanup() frees what was loaded */
}

int hunters_place_all(struct Building* building)
{
    for (int i = 0; i < building->hunter_count; i++) {
        struct Hunter* hunter = building->hunters[i];
        if (recorder_open(&hunter->recorder, ENTITY_HUNTER, hunter->index) != C_OK)
            return C_ERR_IO;
        hunter->room = building->entry;
        room_hunter_place(building->entry, &hunter->recorder);
    }
    return C_OK;
}

void hunters_cleanup(struct Building* building)
{
    for (int i = 0; i < building->hunter_count; i++)
        hunter_destroy(building->hunters[i]);
    free(building->hunters);
    building->hunters = NULL;
    building->hunter_count = 0;
    building->hunter_capacity = 0;
}

/* ---- The turn ---- */

static void hunter_exit(struct Hunter* hunter, enum ExitReason reason)
{
    room_hunter_exit(hunter->room, &hunter->recorder, reason);
    hunter->exit_reason = reason;
    hunter->done = true;
}

/* Moves to dest: leave, remember the room left (unless following the trail), enter. */
static int hunter_move(struct Hunter* hunter, struct Room* dest, bool following)
{
    struct Room* from = hunter->room;
    if (!following && trail_push(&hunter->trail, from) != C_OK)
        return C_ERR_ALLOC;
    room_hunter_leave(from, &hunter->recorder);
    room_hunter_enter(dest, &hunter->recorder, following);
    hunter->room = dest;
    if (dest->van != NULL)
        trail_clear(&hunter->trail);
    return C_OK;
}

/* Takes a free device, preferring types the board doesn't have yet. */
static enum EvidenceType hunter_take_device(struct Hunter* hunter, struct Van* van, EvidenceByte board)
{
    int start = tools_rand_int(0, EVIDENCE_TYPE_COUNT);
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
            enum EvidenceType type = evidence_from_index((start + i) % EVIDENCE_TYPE_COUNT);
            bool wanted = pass == 1 || (board & type) == 0;
            if (wanted && van_take(van, &hunter->recorder, hunter->room->index, type) == C_OK)
                return type;
        }
    }
    return EV_NONE;
}

/* Report, check for a solve, then swap devices. Returns true if the hunter exited. */
static bool hunter_visit_van(struct Hunter* hunter)
{
    struct Van*  van = hunter->room->van;
    int          room_index = hunter->room->index;
    EvidenceByte board = van_report(van, &hunter->recorder, room_index, hunter->found);
    hunter->found = EV_NONE;

    if (evidence_identifies_ghost(board, NULL)) {
        hunter_exit(hunter, EXIT_EVIDENCE);
        return true;
    }
    if (hunter->device != EV_NONE) {
        van_return(van, &hunter->recorder, room_index, hunter->device);
        hunter->device = EV_NONE;
    }
    hunter->device = hunter_take_device(hunter, van, board);
    hunter->heading_back = false;
    hunter->dry_turns = 0;
    return false;
}

static void hunter_search(struct Hunter* hunter)
{
    EvidenceByte found = room_search(hunter->room, &hunter->recorder, hunter->device);
    if (found != EV_NONE) {
        hunter->found |= found;
        hunter->heading_back = true;
    } else if (++hunter->dry_turns >= HUNTER_GIVE_UP_TURNS) {
        hunter->heading_back = true;
    }
}

/* One move: back along the trail, or to a random connected room. */
static void hunter_step(struct Hunter* hunter)
{
    struct Room* dest = NULL;
    bool         following = hunter->heading_back;

    if (following) {
        if (trail_pop(&hunter->trail, &dest) != C_OK)
            return; /* empty trail: already at the entry, so stay for the van */
    } else {
        if (hunter->room->connection_count == 0)
            return;
        dest = hunter->room->connections[tools_rand_int(0, hunter->room->connection_count)];
    }
    hunter_move(hunter, dest, following); /* on a failed allocation the hunter just stays put */
}

void hunter_turn(struct Hunter* hunter)
{
    if (hunter_is_done(hunter))
        return;

    if (room_has_ghost(hunter->room))
        hunter->fear++;

    if (hunter->turns_left <= 0) {
        hunter_exit(hunter, EXIT_DAWN);
        return;
    }
    if (hunter->fear >= hunter->fear_max) {
        hunter_exit(hunter, EXIT_AFRAID);
        return;
    }
    hunter->turns_left--;

    if (hunter->room->van != NULL && (hunter->device == EV_NONE || hunter->heading_back)) {
        if (hunter_visit_van(hunter))
            return;
    }
    if (hunter->device != EV_NONE) {
        hunter_search(hunter);
        hunter_step(hunter);
    }
    record_end_turn(&hunter->recorder);
}

bool hunter_is_done(const struct Hunter* hunter)
{
    return hunter->done;
}

void* hunter_thread(void* arg)
{
    struct Hunter* hunter = arg;
    while (!hunter_is_done(hunter))
        hunter_turn(hunter);
    return NULL;
}

/* ---- Results (P4) ---- */

void results_print(const struct Building* building, enum GhostType actual)
{
    printf("\n=== Results ===\n");
    for (int i = 0; i < building->hunter_count; i++) {
        const struct Hunter* hunter = building->hunters[i];
        printf("%-24s %s\n", hunter->name, exit_reason_to_string(hunter->exit_reason));
    }
    enum GhostType identified;
    if (evidence_identifies_ghost(building->van.board, &identified))
        printf("Case board identifies: %s\n", ghost_to_string(identified));
    else
        printf("Case board does not identify a ghost\n");
    printf("Actual ghost: %s\n", ghost_to_string(actual));
}
