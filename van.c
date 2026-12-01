/* van.c - the van: counting semaphores for devices and the locked case board. */
#include "defs.h"

/* Destroys the first `count` device semaphores. */
static void destroy_devices(struct Van* van, int count)
{
    for (int i = 0; i < count; i++)
        sem_destroy(&van->devices[i]);
}

int van_init(struct Van* van, const uint8_t counts[EVIDENCE_TYPE_COUNT])
{
    van->board = EV_NONE;
    if (pthread_mutex_init(&van->board_lock, NULL) != 0)
        return C_ERR_ALLOC;
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
        if (sem_init(&van->devices[i], 0, counts[i]) != 0) {
            destroy_devices(van, i);
            pthread_mutex_destroy(&van->board_lock);
            return C_ERR_ALLOC;
        }
    }
    return C_OK;
}

void van_destroy(struct Van* van)
{
    destroy_devices(van, EVIDENCE_TYPE_COUNT);
    pthread_mutex_destroy(&van->board_lock);
}

int van_take(struct Van* van, struct Recorder* rec, int room_index, enum EvidenceType device)
{
    int slot = evidence_index(device);
    if (slot < 0)
        return C_ERR_BAD_ARG;
    if (sem_trywait(&van->devices[slot]) != 0)
        return C_ERR_EMPTY;
    record_event(rec, REC_CHECKOUT, room_index, device);
    return C_OK;
}

void van_return(struct Van* van, struct Recorder* rec, int room_index, enum EvidenceType device)
{
    int slot = evidence_index(device);
    if (slot < 0)
        return;
    record_event(rec, REC_RETURN, room_index, device);
    sem_post(&van->devices[slot]);
}

EvidenceByte van_report(struct Van* van, struct Recorder* rec, int room_index, EvidenceByte found)
{
    pthread_mutex_lock(&van->board_lock);
    if (found != EV_NONE) {
        van->board |= found;
        record_event(rec, REC_REPORT, room_index, found);
    }
    EvidenceByte board = van->board;
    pthread_mutex_unlock(&van->board_lock);
    return board;
}
