/* room.c - the room operations hunters use. Each one locks the room, changes it
 * and records the event in a single critical section. */
#include "defs.h"

/* Changes the room's hunter count by delta and records the event, all under the room's lock. */
static void change_hunter_count(struct Room* room, struct Recorder* rec, int delta,
                                enum RecordEvent event, int arg)
{
    pthread_mutex_lock(&room->lock);

    room->hunter_count += delta;
    record_event(rec, event, room->index, arg);

    pthread_mutex_unlock(&room->lock);
}

// Place a hunter in the starting room
void room_hunter_place(struct Room* room, struct Recorder* rec)
{
    change_hunter_count(room, rec, +1, REC_INIT, 0);
}

// Remove a hunter from a room
void room_hunter_leave(struct Room* room, struct Recorder* rec)
{
    change_hunter_count(room, rec, -1, REC_LEAVE, 0);
}

// Move a hunter into a room
void room_hunter_enter(struct Room* room, struct Recorder* rec, bool following)
{
    change_hunter_count(room, rec, +1, REC_ENTER, following);
}

// Remove a hunter from the simulation
void room_hunter_exit(struct Room* room, struct Recorder* rec, enum ExitReason reason)
{
    change_hunter_count(room, rec, -1, REC_EXIT, reason);
}

// Search the room using the hunter's device
EvidenceByte room_search(struct Room* room, struct Recorder* rec, enum EvidenceType device)
{
    EvidenceByte found = EV_NONE;

    pthread_mutex_lock(&room->lock);

    record_event(rec, REC_READ, room->index, device);

    if (room->evidence & device) {
        found = device;
        record_event(rec, REC_FOUND, room->index, found);
    }

    pthread_mutex_unlock(&room->lock);

    return found;
}

// Check if the ghost is in the room
bool room_has_ghost(struct Room* room)
{
    pthread_mutex_lock(&room->lock);

    bool present = room->has_ghost;

    pthread_mutex_unlock(&room->lock);

    return present;
}
