# Final Project: Simulating the Hunt

**Name:** Patrick Akpe, 101348605

**Partner:** Austin Preston, 101381506
## Contributions

- Patrick: Building system, ghost system, Git integration,
  sequential and threaded testing, stress testing,
  memory testing and ThreadSanitizer testing.
- Austin: Hunter system, van system, trail system,
  main simulation loop and README documentation.
A ghost-hunt simulator: hunters from a `.crew` file search a building from a `.bldg` file for a ghost's evidence, either sequentially or with one thread per entity, and the program prints how each hunter exited and whether the ghost was identified.

## Building and Running

```bash
make                                                      # build ./hunt
./hunt data/tanglewood.bldg data/society.crew [--threaded] [--seed N] [--fear N] [--watch]
make test-bldg                                            # PASS/FAIL per test building
./tester data/tanglewood.bldg [--threaded]                # run right after ./hunt
make clean
```

A run ends with each hunter's exit reason, what the case board identifies, and the actual ghost.

## Design

- `building.c` loads/prints/frees the building, `room.c` has locked room operations, `ghost.c` the ghost, `hunter.c` the hunters, crew loading and results, `van.c` the device semaphores and case board, `trail.c` the hunter's room stack.
- The building is loaded from the file, not hard-coded.
- Sequential rounds: the ghost goes first, then hunters in crew order.
- The ghost won't leave a room that has a hunter in it.
- Hunters pick devices the case board lacks first, and head back after a find or 8 dry searches.

## Questions

1. About how long did the project take you (in hours)?
   About [40] hours.

2. What did you find most difficult, frustrating, or confusing?
   Merging the separate parts. The building, ghost, hunter and van code each worked on its own, but combining them in the integration step brought up mismatched headers, missing files in the Makefile, and functions that didn't line up. Getting the locking right was also confusing, especially keeping a room's hunter count, the ghost's presence and the recorded events consistent inside one lock. Chasing compile errors across several files was the most frustrating part.

3. What did you find most interesting?
   Seeing the threaded version run. Once each hunter and the ghost had its own thread, the simulation played out differently from run to run, and I could see how the semaphores shared the devices and how the per-room locks kept things consistent. I also liked how a bitmask in the building file turns into a graph of room pointers.

## Bonus Tasks

None

## Credits

None

## Certification

I/we did not use AI to generate any of the code for this project, and did not give any part of the specification or provided code to an AI system or post it online (yes/no): yes
yes
