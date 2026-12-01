Get-Content ghost.c/* ghost.c: the ghost. It starts in a random room, then on each turn it idles,
 * haunts its room with its own evidence, or moves to a connected room, until dawn. */
#include <stdio.h>

#include "defs.h"

/*
    Sets up the ghost: picks its type and a random room other than the entry,
    opens its recorder, and records REC_INIT there with its type.
    The building is only used here to choose the room; the ghost doesn't keep it.

    out ghost:    the ghost to set up
    in  building: the loaded building
    Returns:
        - C_OK on success
        - C_ERR_IO if the recording file can't be opened
*/
int ghost_place(struct Ghost* ghost, struct Building* building)
{
    int result = recorder_open(&ghost->recorder, ENTITY_GHOST, 0);
    if (result != C_OK) return result;

    ghost->type = ghost_random();
    ghost->turns_left = GHOST_MAX_TURNS;
    ghost->exited = false;

    // Pick a random room, trying again while it's the entry.
    // A building with one room only has the entry, so stop trying then.
    int room_index = tools_rand_int(0, building->room_count);
    while (room_index == building->entry->index && building->room_count > 1) {
        room_index = tools_rand_int(0, building->room_count);
    }

   ghost->room = &building->rooms[room_index];

pthread_mutex_lock(&ghost->room->lock);

ghost->room->has_ghost = true;
record_event(&ghost->recorder, REC_INIT, ghost->room->index, ghost->type);

pthread_mutex_unlock(&ghost->room->lock);

return C_OK;

/*
    Takes one turn. If the ghost is out of turns, it exits and does nothing else.
    Otherwise it picks idle, haunt or move at random, then ends its turn.

    in/out ghost: the ghost taking its turn
*/
void ghost_turn(struct Ghost* ghost)
{
    // Dawn: leave the building. An exiting turn doesn't call record_end_turn().
    if (ghost->turns_left <= 0) {
    pthread_mutex_lock(&ghost->room->lock);

    ghost->room->has_ghost = false;
    record_event(&ghost->recorder, REC_EXIT, ghost->room->index, 0);

    pthread_mutex_unlock(&ghost->room->lock);

    ghost->room = NULL;
    ghost->exited = true;
    return;
}
    ghost->turns_left--;

    int action = tools_rand_int(0, GHOST_ACTION_COUNT);
    if (action == GHOST_HAUNT) {
        ghost_haunt(ghost);
    } else if (action == GHOST_MOVE) {
        ghost_move(ghost);
    }
    // GHOST_IDLE: do nothing this turn

    record_end_turn(&ghost->recorder);
}

/*
    Leaves one of the ghost's three evidence types, chosen at random, in its room.

    in/out ghost: the ghost that haunts
*/
void ghost_haunt(struct Ghost* ghost)
{
    // Collect the evidence types this ghost leaves (its type has exactly three bits set)
    enum EvidenceType choices[EVIDENCE_TYPE_COUNT];
    int choice_count = 0;
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
        enum EvidenceType evidence = evidence_from_index(i);
        if ((ghost->type & evidence) != 0) {
            choices[choice_count] = evidence;
            choice_count++;
        }
    }

    enum EvidenceType chosen = choices[tools_rand_int(0, choice_count)];

    pthread_mutex_lock(&ghost->room->lock);

ghost->room->evidence = ghost->room->evidence | chosen;
record_event(&ghost->recorder, REC_HAUNT, ghost->room->index, chosen);

pthread_mutex_unlock(&ghost->room->lock);

/*
    Moves the ghost to a random connected room. If a hunter is in its room
    (or the room has no connections), the ghost stays where it is.
    Checking for hunters and leaving happen together, so in Part B they go
    inside one lock of the room (G4).

    in/out ghost: the ghost that moves
*/
void ghost_move(struct Ghost* ghost)
{
    struct Room* old_room = ghost->room;

    if (old_room->connection_count == 0) return;

    int choice = tools_rand_int(0, old_room->connection_count);
    struct Room* new_room = old_room->connections[choice];

    pthread_mutex_lock(&old_room->lock);

    if (old_room->hunter_count > 0) {
        pthread_mutex_unlock(&old_room->lock);
        return;
    }

    old_room->has_ghost = false;
    record_event(&ghost->recorder, REC_LEAVE, old_room->index, 0);

    pthread_mutex_unlock(&old_room->lock);

    pthread_mutex_lock(&new_room->lock);

    new_room->has_ghost = true;
    ghost->room = new_room;
    record_event(&ghost->recorder, REC_ENTER, new_room->index, 0);

    pthread_mutex_unlock(&new_room->lock);
}

// Check if the ghost has exited
bool ghost_is_done(const struct Ghost* ghost)
{
    return ghost->exited;
}

// Run the ghost in its own thread
void* ghost_thread(void* arg)
{
    struct Ghost* ghost = arg;

    while (!ghost_is_done(ghost)) {
        ghost_turn(ghost);
    }

    return NULL;
}

// Close the ghost's recording
void ghost_cleanup(struct Ghost* ghost)
{
    recorder_close(&ghost->recorder);
}