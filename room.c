#include "defs.h"

// Place a hunter in the starting room
void room_hunter_place(struct Room* room, struct Recorder* rec)
{
    pthread_mutex_lock(&room->lock);

    room->hunter_count++;
    record_event(rec, REC_INIT, room->index, 0);

    pthread_mutex_unlock(&room->lock);
}

// Remove a hunter from a room
void room_hunter_leave(struct Room* room, struct Recorder* rec)
{
    pthread_mutex_lock(&room->lock);

    room->hunter_count--;
    record_event(rec, REC_LEAVE, room->index, 0);

    pthread_mutex_unlock(&room->lock);
}

// Move a hunter into a room
void room_hunter_enter(struct Room* room, struct Recorder* rec,
                       bool following)
{
    pthread_mutex_lock(&room->lock);

    room->hunter_count++;
    record_event(rec, REC_ENTER, room->index, following);

    pthread_mutex_unlock(&room->lock);
}

// Remove a hunter from the simulation
void room_hunter_exit(struct Room* room, struct Recorder* rec,
                      enum ExitReason reason)
{
    pthread_mutex_lock(&room->lock);

    room->hunter_count--;
    record_event(rec, REC_EXIT, room->index, reason);

    pthread_mutex_unlock(&room->lock);
}

// Search the room using the hunter's device
EvidenceByte room_search(struct Room* room, struct Recorder* rec,
                         enum EvidenceType device)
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