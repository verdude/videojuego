# Videojuego

This is a videogame (videjuego) that currently has only 1 mode but will have multiple modes in the
future.

## Scenes

A scene is a game mode. It will contain a main loop that runs the game.

The Combat Mode loop is currently in main.cpp#main but will be moved to src/combat/scene.hpp when other
modes are added and the game will swap between loops for each scene.

## Combat Mode

A 2d fighting game.

### Loop

This loop in particular operates on a fixed timestep of 60 ticks per second. About 16.667ms between
each tick. The simulation is updated only if enough time has accrued. Multiple ticks will run if
enough time has accrued - this is indicative of poor performance.

### Input

Player 1 moves with A/D and attacks with J/K. Player 2 uses the left/right
arrows and numpad 0/1. Tap J, release it, then tap K to try the two-hit string.

Each fighter owns its own `RecognitionState`. The shared `CommandRecognizer`
advances partial matches using the current tick's input changes and held buttons.
It reports every completed command once. It never replays the history buffer.
A step uses the fighter's facing when that step completes. Turning does not
reinterpret earlier steps.

In [commands.json](data/commands.json), a step maps button names to requirements.
A value of `true` requires down, `false` requires up, and omitted buttons are free.
A press of a required button triggers a chord. A step with only up requirements
needs a release. A wrong press breaks an unfinished sequence, but releasing a
button between taps is fine. Each sequence can advance one step per tick.

Optional `max_gap_ticks` and `max_total_ticks` are inclusive limits between
successive steps and from the first to last step. Omit them for untimed input.
A hold step such as `{"buttons":{"back":true},"min_hold_ticks":5}` completes
once, five ticks after the last required button went down.

### Moves

[FighterDefinition](src/combat/fighterdefinition.cpp) loads [moves.json](data/moves.json)
and resolves animation tags, command names, and move names at startup.
The first eligible binding in the relevant list wins. Neutral and walk use
`actions`. Every other move uses only its own `cancels`, so omitting that list
locks the fighter into the move until completion.

The jab starts on One. The same press starts matching One, Two. A later Two
can match both the standalone attack and the string. During the jab only the
string is eligible. Windows use zero-based simulation ticks and exclude the end.

| Jab tick | Result of completing One, Two |
| --- | --- |
| 1–18 | Buffer the finisher and execute on tick 19 even if both buttons are released. |
| 19–23 | Cancel into the finisher immediately. |
| 24–27 | Reject the follow-up. |
| 28 | The jab has finished. A fresh Two starts a standalone straight. |

`MoveResolver` checks these windows every tick, including idle ticks. A move
has one pending cancel. A higher-priority binding can replace it. Changing moves
discards the pending cancel. Longer strings can retain an unfinished prefix
through a cancel, including a buffered one. A new move accepts its next input
from the following tick. The tests in `tests/string_moves.json` show branching
and a three-attack string.

`duration_ticks` sets gameplay duration at 60 Hz. Neutral and walk loop. Other
moves return to neutral on completion. Aseprite durations determine the visible
pose, with the final pose held through extra recovery. `auto_facing` defaults
to false. Both fighters advance their clocks before turning toward each other
and reading relative inputs. Equal positions preserve the last facing.

The three sample attacks share the punch animation. The jab can cancel into
the finisher even on a whiff. Motion, damage, stun and pushback are defined in
[moves.json](data/moves.json).

### Collision

Each [simulation tick](src/combat/fightsimulation.cpp) advances both fighters,
resolves grounded movement and then collects both hits before applying either.
Fists that meet trade, just like two punches that reach opposing hurtboxes.
Walking into a stationary fighter pushes them at one third of walking speed.

Press **F1** to show pushboxes (blue), hurtboxes (green) and attack boxes
(red when available, orange after connecting). The labels show move ticks
or remaining stun. Press **R** to restart the round. See the
[collision and timing guide](docs/combat-collision.md) for Aseprite setup,
move tuning and replay behavior.

Run `make test` for the full suite, or `make test CTEST_FLAGS='-L collision'`
for collision tests alone.

## Graphics

`src/graphics` should serve as the boundary between the game code and the SDL3 library (aside from
input handling). Keeping SDL isolated and abstracted will make transitioning to other graphics
libraries like vulkan easier in the future.

### TextureStore/Graphics

The TextureStore simply holds loaded SDL Textures, which are GPU render-able versions of a
spritesheet. This can be swapped with other libraries' representations in the future with
minimal effort due to the abstraction around an `SDL_Texture*`.

`src/graphics/graphics.hpp` contains a class to hold and manage the rendering strategy separately
from the rest of the program.

### Animation

Each move references an animation tag. Several moves can share a clip.

Aseprite is the source of truth and the game engine relies on the export metadata to determine
hitboxes, hurtboxes, pushboxes and animations. The Aseprite fork supports
editing all three box types directly on each frame.
[https://github.com/verdude/aseprite](https://github.com/verdude/aseprite).

Aseprite export pairs in `assets/\*.(json|png)` are loaded at startup. The convention is to make
1 spritesheet per character. This may change when additional modes are introduced.

`src/animation/assetstore.hpp` loads and owns all of the loaded spritesheets. The current strategy
is to load all spritesheets at startup and destroy them all when the program exits.
`MoveDefinitions` reference AnimationClips that are loaded in a `SpriteSheet`.

`src/animation/spritesheet.hpp` parses the animations from the aseprite json export into
AnimationClips which contain the full sequence of frames for that specific animation. Aseprite tags
are used to specify the beginning and end of an animation. The name of the spritesheet corresponds to the name
of the in-game entity.

## Plans in order of priority

- input handling
    - tekken-esque combos (more moves and engine support)
- adventure mode
    - engine support
    - story design
    - swap to combat mode triggers and detailed result stats
- more characters
- Combat AI
- character select
- music
- multiplayer fights: netcode with rollback
