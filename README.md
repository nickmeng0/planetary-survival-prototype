# Planetary Survival Prototype Source

C++ source for two systems from a survival game prototype in Unreal Engine 5.7, set on a small spherical voxel planet. Every system calculates geometry and gravity from its position and the planet center.

---

## /HoverVehicle

`HoverMovementComponent.h` / `HoverMovementComponent.cpp`

A kinematic hover vehicle built on `UPawnMovementComponent` without the physics engine. The bike floats at a set height over uneven voxel terrain, tilts to match the ground, steers more slowly at speed, and flies a ballistic arc toward the planet's centre when it leaves the ground.

- Fixed 60 Hz simulation steps keep handling identical at any frame rate.
- Four averaged sphere traces read the ground, ignoring hits too steep to be the riding surface.
- An asymmetric, overdamped height spring and a short airborne grace period keep the bike stable over bumps.
- `VInterpTo` would cause snapping on the last few degrees of recovering from bumps, so the ground tilt is smoothed with a custom easing.

**Tuning**
- Every tunable lives on a struct for live editing in PIE.
- An editor button samples the steering curve to find the peak cornering force to tune visual roll when the bike turns.

---

## /Obelisk

`ObeliskMode.h`, `Obelisk.h/.cpp`, `ObeliskSubsystem.h/.cpp`, `ObeliskTextComponent.h/.cpp`, `ObeliskWorldTextComponent.h/.cpp`, `ObeliskWorldTextActor.h/.cpp`

A huge obelisk orbits the planet, with inscriptions placed around the world. Inscriptions are blank until the player uses a switch to turn the obelisk on. While it's on, each inscription shows authored text that depends on how high the obelisk sits in the sky from where that inscription stands. Flipping the switch also reverses the orbit, which the player uses to move the obelisk until an inscription shows the text they need.

**Text authoring**
- Inscriptions are authored as a list of elevation keys with text, edited in the Details panel and sorted automatically (a debug toggle shows a label's live elevation to help with this).
- Labels can be dragged straight into the level, and show placeholder text in the editor.
- Labels either billboard toward the camera or keep a fixed rotation.

**Orbit (`AObelisk`)**
- Radius, orbit axis and start angle show in the editor with a debug orbit ring.
- There was a bug where the obelisk flips 180 degrees for one frame when its orbit reversed, fixed by making it face the orbit's tangent instead of its velocity.

**Runtime (`UObeliskSubsystem`)**
- A world subsystem tracks whether the obelisk is on and keeps a list of every inscription.
- Text updates run after the orbit each frame when the obelisk is on.