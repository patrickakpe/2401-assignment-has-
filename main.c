/* main.c: runs the drill. For now it loads the building and the crew,
 * prints them, and cleans up. The ghost, hunters' turns and threads come later. */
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

    building_print(&building);
    printf("Crew: %d hunters\n", building.hunter_count);
    for (int i = 0; i < building.hunter_count; i++) {
        printf("  [%d] %s\n", i, building.hunters[i]->name);
    }

    // TODO: place the ghost, run the drill, and print the results.

    building_cleanup(&building);
    return 0;
}
