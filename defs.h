#ifndef DEFS_H
#define DEFS_H

#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>

#include "common.h"
#include "tools.h"

#define ROOM_NAME_LEN           24 /* TODO partner: set from the worksheet's record layout */
#define HUNTER_NAME_LEN         24 /* one name record in a .crew file */
#define HUNTER_MAX_TURNS        200
#define HUNTER_GIVE_UP_TURNS    8  /* searches in a row with no find before heading back */
#define HUNTER_INITIAL_CAPACITY 4

struct Hunter;

/* One link in a hunter's trail of breadcrumbs (a linked-list stack of rooms). */
struct TrailNode {
    struct Room*      room;
    struct TrailNode* next;
};

/* The van: devices (one counting semaphore per type) and the case board. */
struct Van {
    sem_t           devices[EVIDENCE_TYPE_COUNT];
    pthread_mutex_t board_lock;
    EvidenceByte    board;
};

/* PARTNER OWNS: rooms and the building. */
struct Room {
    int             index;
    char            name[ROOM_NAME_LEN];
    struct Room*    connections[BLDG_MAX_ROOMS];
    int             connection_count;
    struct Van*     van;            /* NULL except in the entry */
    bool            ghost_present;
    int             hunter_count;
    EvidenceByte    evidence;
    pthread_mutex_t lock;
};

struct Hunter {
    char              name[HUNTER_NAME_LEN];
    int               index;        /* position in crew order */
    struct Room*      room;
    struct Recorder   recorder;
    int               turns_left;
    int               fear;
    int               fear_max;
    enum EvidenceType device;       /* EV_NONE when not holding one */
    EvidenceByte      found;        /* found but not yet reported */
    bool              heading_back; /* following the trail to the van */
    int               dry_turns;    /* searches since the last find or van visit */
    struct TrailNode* trail;
    enum ExitReason   exit_reason;
    bool              done;
};

struct Building {
    struct Room    rooms[BLDG_MAX_ROOMS];
    int            room_count;
    struct Room*   entry;
    struct Van     van;
    struct Hunter** hunters;        /* growable array of pointers */
    int            hunter_count;
    int            hunter_capacity;
};

/* Required by test_bldg.c */
int  building_load(struct Building* building, const char* path);
void building_print(const struct Building* building);
void building_cleanup(struct Building* building); /* must call hunters_cleanup() and van_destroy() */

/* ---- Room functions: PARTNER IMPLEMENTS (room.c). Each locks the room in Part B,
        changes it, and records, all in one critical section. ---- */
void         room_hunter_place(struct Room* room, struct Recorder* rec);            /* count++, REC_INIT arg 0 */
void         room_hunter_leave(struct Room* room, struct Recorder* rec);            /* count--, REC_LEAVE */
void         room_hunter_enter(struct Room* room, struct Recorder* rec, bool following); /* count++, REC_ENTER arg following */
void         room_hunter_exit(struct Room* room, struct Recorder* rec, enum ExitReason reason); /* count--, REC_EXIT */
EvidenceByte room_search(struct Room* room, struct Recorder* rec, enum EvidenceType device); /* REC_READ; REC_FOUND if present; returns the bit or EV_NONE */
bool         room_has_ghost(struct Room* room);                                     /* locked read of ghost_present */

/* ---- Van (van.c) ---- */
int          van_init(struct Van* van, const uint8_t counts[EVIDENCE_TYPE_COUNT]);  /* sets up devices and board */
void         van_destroy(struct Van* van);                                          /* destroys semaphores and lock */
int          van_take(struct Van* van, struct Recorder* rec, int room_index, enum EvidenceType device);   /* C_OK or C_ERR_EMPTY */
void         van_return(struct Van* van, struct Recorder* rec, int room_index, enum EvidenceType device); /* gives a device back */
EvidenceByte van_report(struct Van* van, struct Recorder* rec, int room_index, EvidenceByte found);       /* adds to the board, returns the board */

/* ---- Trail (trail.c) ---- */
int  trail_push(struct TrailNode** top, struct Room* room);   /* C_OK or C_ERR_ALLOC */
int  trail_pop(struct TrailNode** top, struct Room** room);   /* C_OK or C_ERR_EMPTY */
void trail_clear(struct TrailNode** top);                     /* frees every node */

/* ---- Hunters (hunter.c) ---- */
struct Hunter* hunter_create(const char* name, int index, int fear_max); /* name has HUNTER_NAME_LEN bytes */
void           hunter_destroy(struct Hunter* hunter);                    /* closes recorder, frees trail and hunter */
int            hunters_append(struct Building* building, struct Hunter* hunter); /* grows the array by copying */
int            hunters_load(struct Building* building, const char* path, int fear_max); /* reads a .crew to EOF */
int            hunters_place_all(struct Building* building);             /* opens recorders, starts all at the entry */
void           hunters_cleanup(struct Building* building);               /* frees every hunter and the array */
void           hunter_turn(struct Hunter* hunter);                       /* one full turn */
bool           hunter_is_done(const struct Hunter* hunter);              /* true once it has exited */
void*          hunter_thread(void* arg);                                 /* Part B: arg is a struct Hunter* */
void           results_print(const struct Building* building, enum GhostType actual); /* P4 */

#endif
