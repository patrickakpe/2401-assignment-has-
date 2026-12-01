/* building.c: loads, prints and frees the building (its rooms, van and hunters),
 * and loads the crew of hunters from a .crew file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "defs.h"

/* Destroys the locks of the first `count` rooms. */
static void destroy_room_locks(struct Building* building, int count)
{
    for (int i = 0; i < count; i++)
        pthread_mutex_destroy(&building->rooms[i].lock);
}

/*
    Loads a building from a .bldg file: the header, then one record per room,
    then connects the rooms using each record's connection bits.

    out building: the building to fill in
    in  path:     path to the .bldg file
    Returns:
        - C_OK on success
        - C_ERR_IO if the file can't be opened
        - C_ERR_BAD_INPUT if the file is short, doesn't start with BLDG,
          has 0 or more than BLDG_MAX_ROOMS rooms, or names an entry that doesn't exist
*/
int building_load(struct Building* building, const char* path)
{
    // Start empty, so building_cleanup() is safe even if loading fails
    building->room_count = 0;
    building->entry = NULL;
    building->hunters = NULL;
    building->hunter_count = 0;
    building->hunter_capacity = 0;

    FILE* file = fopen(path, "rb");
    if (file == NULL) return C_ERR_IO;

    // Read and check the header, then every room record, keeping each
    // room's connection bits for later. Any failure closes the file once, below.
    struct BuildingHeader header;
    uint32_t connection_bits[BLDG_MAX_ROOMS];
    bool valid = fread(&header, sizeof(header), 1, file) == 1 &&
                 memcmp(header.magic, BLDG_MAGIC, BLDG_MAGIC_LEN) == 0 &&
                 header.room_count != 0 &&
                 header.room_count <= BLDG_MAX_ROOMS &&
                 header.entry < header.room_count;

    for (int i = 0; valid && i < header.room_count; i++) {
        struct RoomRecord record;
        valid = fread(&record, sizeof(record), 1, file) == 1;
        if (!valid) break;

        struct Room* room = &building->rooms[i];
        memcpy(room->name, record.name, NAME_LEN);
        room->name[NAME_LEN] = '\0';
        room->index = i;
        room->connection_count = 0;
        room->van = NULL;
        room->hunter_count = 0;
        room->has_ghost = false;
        room->evidence = EV_NONE;
        connection_bits[i] = record.connections;
    }
    fclose(file);
    if (!valid) return C_ERR_BAD_INPUT;

    // Connect the rooms: bit j of room i's mask means room i connects to room j
    for (int i = 0; i < header.room_count; i++) {
        struct Room* room = &building->rooms[i];
        for (int j = 0; j < header.room_count; j++) {
            if (connection_bits[i] & ((uint32_t)1 << j)) {
                room->connections[room->connection_count] = &building->rooms[j];
                room->connection_count++;
            }
        }
    }

    // Initialize the van
    int result = van_init(&building->van, header.devices);
    if (result != C_OK) return result;

    // Initialize each room's mutex
    for (int i = 0; i < header.room_count; i++) {
        if (pthread_mutex_init(&building->rooms[i].lock, NULL) != 0) {
            destroy_room_locks(building, i);
            van_destroy(&building->van);
            return C_ERR_ALLOC;
        }
    }

    building->room_count = header.room_count;
    building->entry = &building->rooms[header.entry];
    building->entry->van = &building->van;
    return C_OK;
}

/*
    Prints the building, with rooms in file order and connections in room order:
        Building: 4 rooms, entry: Entry
        [0] Entry -> Parlour, Kitchen

    in building: the building to print
*/
void building_print(const struct Building* building)
{
    printf("Building: %d rooms, entry: %s\n", building->room_count, building->entry->name);

    for (int i = 0; i < building->room_count; i++) {
        const struct Room* room = &building->rooms[i];
        printf("[%d] %s ->", room->index, room->name);

        for (int j = 0; j < room->connection_count; j++) {
            if (j > 0) printf(",");
            printf(" %s", room->connections[j]->name);
        }
        printf("\n");
    }
}

/*
    Frees everything the building owns: each hunter, then the hunter array.
    The rooms and the van are part of the struct itself, so they need no freeing.

    in/out building: the building to clean up
*/
void building_cleanup(struct Building* building)
{
    hunters_cleanup(building);
    destroy_room_locks(building, building->room_count);

    if (building->entry != NULL) {
        van_destroy(&building->van);
    }

    building->room_count = 0;
    building->entry = NULL;
}
