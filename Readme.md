# FPS Gore (`plasma.fpsgore`)

Connects [Character Gore](https://github.com/PlasmaEngine/plasma.gore) (`plasma.gore`) to the FPS Framework
(`plasma.fps`). Neither of the two needs the other; this package is only for games that use both.

## Quick start

Add an **FPS Gore** component to the object that has the character's **FPS Health**. That is all: the component brings a Gore
component along when there is none. Add a Gore component yourself only to choose another profile, such as `GoreRobot`.

## What it does

- **Cuts in the size of the weapon.** Each damage type has its own width, length and depth. Stronger hits make bigger cuts.
- **Only real hits leave wounds.** Hits that the health refuses, such as friendly fire or hits stopped by armour, leave
  nothing. Neither do falling and drowning.
- **Death and revival.** The gore rules for dead bodies apply as soon as the character dies, and a revived character is whole
  again.
- **Weapons.** A character that loses the arm that holds its weapon drops the weapon and is unarmed until it is revived. A
  weapon that isn't in a hand, like that of a first-person player, is dropped with the first lost arm. Another one can then
  be used until the second arm is gone.
- **Network games.** When a multiplayer session is bound to the FPS Framework, characters count as shared: the Gore setting of
  the player at the server only decides what that player sees.

## Cuts

The property **Cuts** takes a **Custom Data** asset of the type `plFpsGoreCuts`, with one entry per damage type. The default,
`Assets/FpsGore/FpsGoreCuts`, has the starter damage types of the FPS Framework:

| Damage type | Wound | Size at this damage | Through bone from |
| --- | --- | --- | --- |
| Ballistic | round, 4.5 cm wide, 12 cm deep | 30 | 45 |
| Melee | blade, 16 cm long, 3 cm wide, 7 cm deep | 45 | 80 |
| Explosive | blast, 16 cm wide, 10 cm deep | 80 | 60 |

Weaker and stronger hits scale the size from half to double. A damage type without an entry makes round wounds that grow with
the damage.

## Packages it needs

| Package | Why |
| --- | --- |
| `plasma.gore` | Wounds, holes, lost limbs and blood. |
| `plasma.fps` | Health, damage types, weapons and inventory. |

## Building

```bash
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build FpsGorePlugin
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build FpsGoreTest
```

`plasma.gore`, `plasma.fps` and the packages they need must be built first, side by side with this one. `FpsGoreTest` is a
console program without a window; run it with the engine's binaries on `PATH`.
