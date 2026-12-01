#ifndef DEFS_H
#define DEFS_H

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

struct Van {
    int          devices[EVIDENCE_TYPE_COUNT]; // free devices of each type, in evidence_index() order
    EvidenceByte case_board;                   // evidence reported by the hunters
};

struct Room {
    char         name[NAME_LEN + 1];                 // +1 so the name is always terminated
    int          index;                              // position in the .bldg file
    struct Room* connections[BLDG_MAX_ROOMS];        // connected rooms, in room order
    int          connection_count;
    struct Van*  van;                                // the building's van in the entry, NULL elsewhere
    int          hunter_count;                       // hunters currently in this room
    bool         has_ghost;                          // true while the ghost is in this room
    EvidenceByte evidence;                           // evidence the ghost has left here
};

struct Hunter {
    char name[NAME_LEN + 1];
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
int  building_load(struct Building* building, const char* path);

/* Prints the building: its room count, entry, and each room with its connections. */
void building_print(const struct Building* building);

/* Frees everything the building owns, including its hunters. */
void building_cleanup(struct Building* building);

/* Loads every hunter in a .crew file into the building; returns C_OK, C_ERR_IO or C_ERR_ALLOC. */
int  building_load_crew(struct Building* building, const char* path);

/* Allocates one hunter with the given name; returns C_OK or C_ERR_ALLOC. */
int  hunter_create(struct Hunter** hunter, const char* name);

/* Adds a hunter to the building's array, growing it if full; returns C_OK or C_ERR_ALLOC. */
int  hunters_append(struct Building* building, struct Hunter* hunter);

/* ---- Ghost functions (ghost.c) ---- */

/* Picks the ghost's type and a random starting room other than the entry, and records REC_INIT; returns C_OK or C_ERR_IO. */
int  ghost_place(struct Ghost* ghost, struct Building* building);

/* Takes one ghost turn: exits at dawn, otherwise idles, haunts or moves, then ends the turn. */
void ghost_turn(struct Ghost* ghost);

/* Leaves one of the ghost's own evidence types in its room and records REC_HAUNT. */
void ghost_haunt(struct Ghost* ghost);

/* Moves the ghost to a random connected room, unless a hunter is in its room. */
void ghost_move(struct Ghost* ghost);

#endif
