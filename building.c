/* building.c: loads, prints and frees the building (its rooms, van and hunters),
 * and loads the crew of hunters from a .crew file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "defs.h"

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

    // Read and check the header
    struct BuildingHeader header;
    if (fread(&header, sizeof(header), 1, file) != 1 ||
        memcmp(header.magic, BLDG_MAGIC, BLDG_MAGIC_LEN) != 0 ||
        header.room_count == 0 ||
        header.room_count > BLDG_MAX_ROOMS ||
        header.entry >= header.room_count) {
        fclose(file);
        return C_ERR_BAD_INPUT;
    }

    // Read every room record, keeping each room's connection bits for later
    uint32_t connection_bits[BLDG_MAX_ROOMS];
    for (int i = 0; i < header.room_count; i++) {
        struct RoomRecord record;
        if (fread(&record, sizeof(record), 1, file) != 1) {
            fclose(file);
            return C_ERR_BAD_INPUT;
        }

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

    // Set up the van and park it at the entry
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
        building->van.devices[i] = header.devices[i];
    }
    building->van.case_board = EV_NONE;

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
    for (int i = 0; i < building->hunter_count; i++) {
        free(building->hunters[i]);
    }
    free(building->hunters);

    building->hunters = NULL;
    building->hunter_count = 0;
    building->hunter_capacity = 0;
}

/*
    Loads every hunter from a .crew file, reading 24-byte names until the file runs out.
    Hunters already loaded stay in the building if this fails; building_cleanup() frees them.

    in/out building: the building that will own the hunters
    in     path:     path to the .crew file
    Returns:
        - C_OK on success
        - C_ERR_IO if the file can't be opened
        - C_ERR_ALLOC if memory runs out
*/
int building_load_crew(struct Building* building, const char* path)
{
    FILE* file = fopen(path, "rb");
    if (file == NULL) return C_ERR_IO;

    char name[NAME_LEN + 1];
    while (fread(name, NAME_LEN, 1, file) == 1) {
        name[NAME_LEN] = '\0';

        struct Hunter* hunter;
        if (hunter_create(&hunter, name) != C_OK) {
            fclose(file);
            return C_ERR_ALLOC;
        }
        if (hunters_append(building, hunter) != C_OK) {
            free(hunter);
            fclose(file);
            return C_ERR_ALLOC;
        }
    }

    fclose(file);
    return C_OK;
}

/*
    Allocates one hunter and gives it a name.

    out hunter: set to the new hunter
    in  name:   the hunter's name (at most NAME_LEN characters are kept)
    Returns:
        - C_OK on success
        - C_ERR_ALLOC if memory runs out
*/
int hunter_create(struct Hunter** hunter, const char* name)
{
    struct Hunter* new_hunter = malloc(sizeof(struct Hunter));
    if (new_hunter == NULL) return C_ERR_ALLOC;

    strncpy(new_hunter->name, name, NAME_LEN);
    new_hunter->name[NAME_LEN] = '\0';

    *hunter = new_hunter;
    return C_OK;
}

/*
    Adds a hunter to the end of the building's hunter array. When the array is
    full, it allocates one twice as big, copies the pointers over, and frees the old one.

    in/out building: the building whose array grows
    in     hunter:   the hunter to add; the building now owns it
    Returns:
        - C_OK on success
        - C_ERR_ALLOC if memory runs out (the array is left unchanged)
*/
int hunters_append(struct Building* building, struct Hunter* hunter)
{
    if (building->hunter_count == building->hunter_capacity) {
        int new_capacity = building->hunter_capacity * 2;
        if (new_capacity == 0) new_capacity = HUNTERS_START_CAPACITY;

        struct Hunter** new_array = malloc(new_capacity * sizeof(struct Hunter*));
        if (new_array == NULL) return C_ERR_ALLOC;

        for (int i = 0; i < building->hunter_count; i++) {
            new_array[i] = building->hunters[i];
        }
        free(building->hunters);

        building->hunters = new_array;
        building->hunter_capacity = new_capacity;
    }

    building->hunters[building->hunter_count] = hunter;
    building->hunter_count++;
    return C_OK;
}
