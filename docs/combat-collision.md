# Grounded combat at 60 Hz

## Authoring a fighter

Use the [Aseprite fork](https://github.com/verdude/aseprite/commit/32914e597d82e58b8af0d5796d3cc1c820290fcf)
to draw boxes on animation frames. Export a JSON array with a pivot slice,
the move tags and a required `hitstun` tag.

| Frame data | Role | F1 overlay |
| --- | --- | --- |
| `hurtboxes` | Where a strike can land, including during stun | Green |
| `hitboxes` | Where an attack can strike | Red while available, orange once spent |
| `pushboxes` | Body separation and stage boundaries | Blue |

[SpriteSheet::load](../src/animation/spritesheet.cpp) subtracts the pivot from
each box's canvas-space `bounds`. Trimming, atlas coordinates and display scaling
do not affect reach. Facing left mirrors the full rectangle around the anchor.
Boxes need positive overlap on both axes to hit. Touching edges are safe.

**Temporary pushbox fallback.** A frame with missing or empty `pushboxes` uses a
24 × 32 px rectangle centered horizontally on the pivot and extending upward.
Each frame's authored boxes replace that fallback automatically. Keep the
torso width fairly stable between poses to avoid unintended movement.
For multiple boxes, the vertically overlapping pair requiring the most
horizontal separation determines the gap.

## Tuning a move

The [current attacks](../data/moves.json) share the punch clip. Distances
are unscaled canvas pixels. Tick windows include the start and exclude the end.

| Move | Damage | Forward motion | Hitstun | Pushback |
| --- | ---: | --- | ---: | --- |
| Jab | 1 | Stationary | 20 ticks | 8 px over 4 ticks |
| Straight | 2 | 8 px over [10, 18) | 16 ticks | 16 px over 6 ticks |
| Finisher | 3 | 4 px over [14, 18) | 24 ticks | 24 px over 8 ticks |

`motion` is an optional list of ordered, non-overlapping segments. Each segment
has `ticks` and a signed `forward_px` distance relative to facing at move entry.
Negative distances retreat. Movement applies on whiff and ends on interruption.
Simulation uses 24 integer subpixels per pixel. Each tick takes the difference
between successive cumulative distances, so rounding never loses travel.

Damaging moves specify `damage` and `on_hit`. Set `hitstun_ticks`,
`pushback_px` and `pushback_ticks` independently. The attack requests a
`reaction` type. The defender maps `standing` to its own `hitstun` clip by
default. A fighter can map additional types to clip tags in a top-level
`reactions` object. Match setup validates both fighters' requested types.

The final punch pose is active on ticks 18–23. Holding that sprite through
extra recovery keeps its hurtboxes and pushboxes but disables its strike.
Each attack instance can connect once, even if several boxes touch.
Cancelling into a new attack gives it a fresh opportunity to hit.

## Timing the jab string

A hit on tick T locks the next H ticks. The first actionable tick is T + H + 1.
The reaction starts immediately and its animation holds or ends with stun.
Knockback begins the following tick. A new hit during stun replaces the
reaction, timer and pushback. An interruption clears pending cancels and
unfinished strings. Held directions still update while stunned.

For a jab started on tick 0 that connects on 18, the defender can act on 39.
A buffered finisher begins on 19 and first reaches out on 37. Starting on
20 still beats recovery. Starting on 21 lets the defender act on the tick
the finisher becomes active. All of these cancels also work on whiff.

With the current sheet and temporary pushboxes, a 38 px starting gap becomes
42 px after the jab pushes 8 px and the finisher advances 4 px. The finisher
hits on tick 37. Starting at 39 px misses that tick. A later active tick can
still catch the defender after their hurtboxes change. Walls absorb excess
pushback, so the same string can reach farther in the corner.

## Simulation and replay

[FightScene](../src/combat/scene.cpp) gathers logical button changes for each
player and calls [FightSimulation::step](../src/combat/fightsimulation.cpp).

1. Advance both clocks, update facing and process both players' inputs and movement.
2. Preserve starting side order even on fast lunges. A walker pushes a stationary
   opponent at one third of walking speed. Opposing walks stop at contact.
   Lunges stop at the opponent and retreat is free. Walls limit both fighters.
3. Check both attacks before interrupting either. Two hits to opposing bodies
   or two overlapping active strikes cause a trade. Each fighter receives the
   opposing attack's full effect once. A single body hit interrupts only its target.
4. Commit both results, correct any overlap from a wider reaction pose, return
   tick-stamped hit flags and stop the round if either fighter reached zero HP.
   Double KOs are possible. Press **R** to restart.

Copying a simulation snapshots both fighters, including held buttons and their
timestamps, recognition progress, pending cancels, motion, HP and stun.
Keep the immutable definitions and their sprite sheets alive across snapshots.
Restore a copy and supply the original or corrected button changes at their
respective ticks. Controllers and rendering stay outside the simulation.

Run `make test CTEST_FLAGS='-L collision'` for the [collision tests](../tests/collision_test.cpp).
Network transport, prediction, hitstop, airborne movement and weight are deferred.
