#ifndef DEFS_H
#define DEFS_H

#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>

#include "common.h"
#include "tools.h"

/* ---- Constants ---- */

#define NAME_LEN              24 // bytes in a room or hunter name in the .bldg and .crew files
#define BLDG_MAGIC            "BLDG"
#define BLDG_MAGIC_LEN        4
#define HUNTERS_START_CAPACITY 4 // the hunter array starts this big and doubles when full
#define GHOST_MAX_TURNS       200 // the ghost's turn budget: it leaves at dawn after this many turns

/* What the ghost does on a turn. GHOST_ACTION_COUNT is how many actions there are. */
enum GhostAction { GHOST_IDLE, GHOST_HAUNT, GHOST_MOVE, GHOST_ACTION_COUNT };

/* ---- File records (match the file byte for byte, no padding) ---- */

struct BuildingHeader {
    char     magic[BLDG_MAGIC_LEN];          // "BLDG", no terminator
    uint8_t  version;                        // currently 1
    uint8_t  entry;                          // index of the entry room
    uint16_t room_count;                     // number of room records after the header
    uint8_t  devices[EVIDENCE_TYPE_COUNT];   // devices of each type, in evidence_index() order
    uint8_t  reserved[3];                    // always 0
};

struct RoomRecord {
    char     name[NAME_LEN];  // null-terminated, padded with zeros
    uint32_t connections;     // bit j is set when this room connects to room j
};

/* ---- Simulation structures ---- */


struct Room {
    char         name[NAME_LEN + 1];                 // +1 so the name is always terminated
    int          index;                              // position in the .bldg file
    struct Room* connections[BLDG_MAX_ROOMS];        // connected rooms, in room order
    int          connection_count;
    struct Van*  van;                                // the building's van in the entry, NULL elsewhere
    int          hunter_count;                       // hunters currently in this room
    bool         has_ghost;                          // true while the ghost is in this room
    EvidenceByte evidence;                           // evidence the ghost has left here
    pthread_mutex_t lock;
};

/* The van: devices (one counting semaphore per type) and the case board. */
struct Van {
    sem_t           devices[EVIDENCE_TYPE_COUNT];
    pthread_mutex_t board_lock;
    EvidenceByte    board;
};


struct Building {
    struct Room     rooms[BLDG_MAX_ROOMS]; // rooms in file order; only room_count are used
    int             room_count;
    struct Room*    entry;                 // where the van is parked
    struct Van      van;
    struct Hunter** hunters;               // growable array of pointers, in crew order
    int             hunter_count;
    int             hunter_capacity;
};

struct Ghost {
    enum GhostType  type;       // which ghost it is (its three evidence bits)
    struct Room*    room;       // the room it's in; it never stores the building
    int             turns_left; // turns until dawn
    bool            exited;     // true once it has left the building
    struct Recorder recorder;   // its own recording, rec-g0.bin
};

/* ---- Building functions (building.c) ---- */

/* Loads the rooms, connections and van from a .bldg file; returns C_OK, C_ERR_IO or C_ERR_BAD_INPUT. */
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


/* Required by test_bldg.c */
int  building_load(struct Building* building, const char* path);

/* Prints the building: its room count, entry, and each room with its connections. */
void building_print(const struct Building* building);

/* Frees everything the building owns, including its hunters. */
void building_cleanup(struct Building* building);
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

/* Picks the ghost's type and a random starting room other than the entry, and records REC_INIT; returns C_OK or C_ERR_IO. */
int  ghost_place(struct Ghost* ghost, struct Building* building);

/* Takes one ghost turn: exits at dawn, otherwise idles, haunts or moves, then ends the turn. */
void ghost_turn(struct Ghost* ghost);

/* Leaves one of the ghost's own evidence types in its room and records REC_HAUNT. */
void ghost_haunt(struct Ghost* ghost);

/* Moves the ghost to a random connected room, unless a hunter is in its room. */
void ghost_move(struct Ghost* ghost);

#endif
bool ghost_is_done(const struct Ghost* ghost);
void* ghost_thread(void* arg);
void ghost_cleanup(struct Ghost* ghost);