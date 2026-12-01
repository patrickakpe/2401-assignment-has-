/* main.c: runs the drill. It loads the building and the crew, places the ghost,
 * runs rounds until the ghost has left, prints the results, and cleans up.
 * The hunters' turns and threads come later. */
#include <stdio.h>

#include "defs.h"

int main(int argc, char* argv[])
{
    struct Config config;
    if (tools_parse_args(argc, argv, &config) != C_OK) return 1;

    struct Building building;
    int result = building_load(&building, config.building);
    if (result != C_OK) {
        printf("Could not load %s: %s\n", config.building, c_strerror(result));
        return 1;
    }

    result = building_load_crew(&building, config.crew);
    if (result != C_OK) {
        printf("Could not load %s: %s\n", config.crew, c_strerror(result));
        building_cleanup(&building);
        return 1;
    }

    struct Ghost ghost;
    result = ghost_place(&ghost, &building);
    if (result != C_OK) {
        printf("Could not place the ghost: %s\n", c_strerror(result));
        building_cleanup(&building);
        return 1;
    }

    // Each round: the ghost takes a turn, then each hunter in crew order.
    // TODO (hunters): add each hunter's turn, and keep going until everyone has left.
    while (!ghost.exited) {
        ghost_turn(&ghost);
    }

    recorder_close(&ghost.recorder);

    // TODO (hunters): print each hunter's exit reason and what the case board identifies.
    printf("The ghost was a %s\n", ghost_to_string(ghost.type));

    building_cleanup(&building);
    return 0;
}
