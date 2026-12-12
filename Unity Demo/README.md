# ProceduralAudioDemo (Unity 6000.3, FMOD for Unity 2.02)

A first-person room for trying the procedural contact sounds in a game scene.
The sound goes through **FMOD**. Every object has its own FMOD event, played
by the ProcAudio Contact plug-in (`cpp/plugins/fmod`). The game only sends
contacts: who touched what, how fast, and whether it was an impact, a roll or
a slide.

Open `Assets/Scenes/ImpactDemo.unity` and press Play. At start the contact
manager plays silent instances that build the plug-in's rolling and sliding
tables (about 23 s; the HUD shows "Warming up… N left", then the log prints
"Warm-up done in X s").

## Controls

| | |
|---|---|
| WASD, Shift, Space | move, run, jump |
| Q / E | lower / raise the view (eye height 0.3–2.4 m, Shift for faster). Lower it to the table to press and slide objects on it |
| Left click | pick up / let go |
| Right click | throw (while holding) |
| Mouse wheel | hold distance |
| Aim at the floor or table while holding | the object is pressed onto it; move the mouse to slide it (a held ball slides). A picked-up object first comes 25 cm toward you and off the surface, so aim a little lower (or scroll out) to press it down again. A held ball is pressed gently (about its own weight, touching down at ~0.1 m/s) and does not bounce while held, so it slides instead of hitting. A held object keeps the orientation it was picked up with (it does not turn with the view or tip on the surface), so it slides without wobbling |
| Walk into a box | push it |
| 1–7 or the dropdown | ground surface: polished concrete (30 cm slab), wood, varnished wood, tiles, carpet, stone, steel deck |
| R | reset all objects |
| M | slide surfaces, for A/B listening: Tuned presets (by ear) → Measured roughness → Measured, level matched. The HUD shows which is active |
| Tab | free the cursor for the panel; click the scene to look again |
| Esc | quit the demo (in a build; in the Unity Editor it frees the cursor, as Tab) |

### A/B: tuned vs measured surface roughness

The floors' roughness presets were set by ear. **Measured** sets each floor
whose roughness has been published to that measurement: the profile's R_a after
a 0.8 mm cut-off matches oiled wood floors (3.2 µm), polyurethane-coated
floors (0.35 µm), porcelain tiles (1.9 µm) and hot-rolled steel (1.25 µm).
Concrete, stone, rug and foam have no measurement and keep their presets. It
also drops the slide's −18 dB output trim, so a slide is what the model
gives. **Measured, level matched** is the same sound scaled so that the
demo's median slide is as loud as with the tuned presets, so only the timbre
differs.

Only slides change; impacts and rolls are identical in all three. Measured
slides are a median 21 dB louder than tuned (18 dB from the trim, the rest from
the rougher surfaces; 17.6–36 dB depending on object and floor). They are
also grainier: on the rougher surfaces a sliding face keeps lifting off and
landing (a wooden box at 0.5 m/s lands 1000–1700 times a second on the
measured wood floor, tiles and steel deck, against 0–90 with the tuned
presets; `procaudio_render slide_grain`). The first
switch to a measured set warms up its slide tables (the HUD counts them down).
The levels come from `procaudio_render demo_levels 48000 <set>`.

## FMOD side

FMOD project: `FMOD Test/FMOD_Project_Test`. It builds its banks into
`Assets/FMODBuild/Desktop`.

**Events.** Three per object, one per kind of motion, all in the Impacts bank:

| event | plays | routed to |
|---|---|---|
| `event:/Objects/Impacts/<Name>` | impacts (the event the scene's SoundBody references) | `bus:/Contact/Impacts` |
| `event:/Objects/Rolling/<Name>` | rolling | `bus:/Contact/Rolling` |
| `event:/Objects/Sliding/<Name>` | sliding | `bus:/Contact/Sliding` |

Each event holds one ProcAudio Contact instrument with that object's
body baked in (shape, material, size), and its motion and Level fixed:
Impact 0 dB (the three cardboard boxes −3 dB, an optional 7th column of
OBJECTS in the event script), Roll +35, Slide +20. Those levels are the
model's calibration. ContactAudioManager picks the event by motion: the
SoundBody's event for an impact, and the object's Rolling / Sliding event
(found by path) for a roll or slide; banks without them fall back to the
SoundBody's event. The impact events lay directly in Objects until 2026-12-12;
the event script moved them into Objects/Impacts, which kept their GUIDs. The other body is never baked in:
the game describes it through parameters, so any object can meet any other
object or surface without authoring the combinations. Each event's spatializer
uses inverse distance rolloff (1/r, −6 dB per doubling of distance) from 1 m,
where the plug-in is calibrated, to 20 m. Studio's default, Linear Squared,
barely attenuated at room distances and then fell off fast.

**Mixing.** A sound designer sets levels in FMOD Studio, live over Live
Update, without touching Unity:
- a whole kind of motion: the fader of `bus:/Contact/Impacts`, `Rolling` or
  `Sliding` (Mixer window); all contact sounds: `bus:/Contact`;
- one object's motion: that event's volume.

The faders start at 0 dB, where the demo sounds as it did with one event per
object (checked offline through FMOD on 2026-12-12: impacts and rolls
sample-identical, slides within their run-to-run spread of 0.1 dB; Rolling at
−10 dB lowered a roll by 10 dB and left a drop unchanged). Re-running the
event script keeps the buses' faders and effects. Turning a bus up cannot
push the plug-in into its limiter (that sits inside the plug-in), but it can
clip the master bus. Slide was once +50 dB, which put slides on concrete as
loud as the drops: Slide +20 and Roll +35 leave rolls and slides 25-35 dB
under a drop, as heard in a room.

**Parameters.** Shared presets in the "ProcAudio Contact" folder:

| parameter | values | drives |
|---|---|---|
| Motion | Impact, Roll, Slide | nothing since 2026-12-12: each event's motion and Level are fixed (Events above). The game still sets it |
| Speed | m/s, 0–20 | hit speed, or rolling / slip speed. The game caps a hit at 20 m/s, but at 10 m/s when glass or ceramic is involved (a glass object, or the tiled floor), so hard throws of those stay at the level they had |
| Held | Free, Held | Game Obj Mount |
| Target Shape | Ball, Stick, Box, Panel, Ground | Game Target |
| Target Material | metal … ceramic | Game Tgt Mat |
| Target Finish | Bare, Polished, Tiled, Carpeted | Game Tgt Finish |
| Target Mount | Free, Held, Resting, Built-in | Game Tgt Mount |
| Target Size | m | Tgt Size |
| Target Thickness | m (0 = auto) | Tgt Thickness |
| Surface Data | Tuned, Measured, Measured matched | Surface Data (plug-in v2.6): which roughness the target's slides read |

FMOD Studio applies automation to float plug-in parameters only, so the
dropdowns are driven through the plug-in's v2.5 "Game" floats (−1 = off, else
the dropdown index). Two other quirks shape the automation the script writes:
- A labeled parameter holds the value of the point at or below it, so every
  label has its own automation point.
- A labeled parameter's maximum is exclusive: the script sets it to the number
  of labels. Until 2026-12-09 it was one less, and the runtime clamped every
  last label to the one before it. Ground became Panel, Built-in became
  Resting, Carpeted became Tiled, ceramic became concrete, Held became Free,
  and Slide became Roll, playing at Roll's +35 dB instead of +20. Checked
  offline by rendering the events through the banks and reading the
  plug-in's play log.
- On a dial with a breakpoint curve (Speed, Tgt Size, Tgt Thickness), Studio
  interpolates in dial-position space, so there is a point at every
  breakpoint.

**Timeline.**
- The instrument fills 0–0.1 s and is Async + Cut, with a 2.5 s AHDSR
  release.
- A sustain point at 0.05 s holds only while Motion is Roll or Slide.
- An impact therefore rings out by itself.
- A roll or slide plays until the game stops the instance.

**Regenerating the events.** The events are generated by
`FMOD Test/scripts/procaudio_demo_events.js`. With FMOD Studio closed:

```powershell
& "C:\Program Files\FMOD SoundSystem\FMOD Studio 2.02.23\fmodstudiocl.exe" -script "FMOD Test\scripts\procaudio_demo_events.js" "FMOD Test\FMOD_Project_Test\FMOD_Project_Test.fspro"
& "C:\Program Files\FMOD SoundSystem\FMOD Studio 2.02.23\fmodstudiocl.exe" -build "FMOD Test\FMOD_Project_Test\FMOD_Project_Test.fspro"
```

Re-running refills existing events in place and keeps their GUIDs, which
the scene references. If events are ever recreated (new GUIDs, same paths),
run **ProcAudio ▸ Re-link Object Events** in Unity. It changes nothing else
in the scene.

**Plug-in.** `procaudio_fmod.dll` lives in
`Assets/Plugins/FMOD/platforms/win/lib/x86_64` and is listed under FMOD
Settings ▸ Dynamic Plugins as `procaudio_fmod`. Building the CMake target
`procaudio_fmod` copies it there. Close the Unity Editor first, because it
locks the DLL.

## Unity side

`Assets/ProcAudio/Runtime/`:

| file | role |
|---|---|
| `SoundBody.cs` | on every object and surface: its `BodyDescription` (what the plug-in models when it is the target) and, for objects, its FMOD event; forwards collisions |
| `ContactAudioManager.cs` | the contact router (one per scene); see below |
| `BodyDescription.cs` | shape / material / size / mount / finish (same order as the plug-in and the FMOD labels) |
| `SurfaceSelector.cs`, `SurfaceLook.cs` | floor switching (description, look, physics material), procedural textures |
| `FirstPersonController.cs`, `ObjectGrabber.cs` | player, pushing, grabbing |
| `DemoHUD.cs` | panel, dropdown, FMOD master volume, readouts |

What `ContactAudioManager` does:

- **One sound per contact.** Unity reports a collision to both rigidbodies,
  so each pair has one owner and only the owner's report counts:
  - an object against a surface: the object owns it;
  - two objects: the ball (it rolls), else the held one, else the lighter
    one.

  The owner's event plays the pair.
- **Impacts.** `OnCollisionEnter` creates a one-shot instance with
  Motion = Impact and Speed = the normal speed.
- **Rolls and slides.** `OnCollisionStay` keeps one instance per touching
  pair. Speed is updated every physics step, and the instance is stopped when
  the contact ends.
- **Load gate.** A roll or slide sounds only while the contact carries at
  least 30% of the object's weight (`Collision.impulse` ÷ timestep ÷ m·g,
  smoothed over 30 ms) and has lasted 50 ms. Contacts moving apart steadily
  (lifting off) stay silent, and a slide's volume follows its load, capped at
  the resting weight. Picking an object up or brushing it over a surface no
  longer whooshes.
- **Debounce:**
  - a minimum speed;
  - a per-pair cooldown;
  - contact chatter of a pair already touching must be a real re-hit
    (≥ 0.35 m/s);
  - no restart of a pair's roll / slide more often than every 0.25 s;
  - caps on new impacts per step and on running rolls / slides;
  - after an impact, a pair's roll / slide waits before it starts: 0.05 s
    after a small drop (≤ 1 m/s, such as a ball rolling off the ramp onto the
    floor), up to 0.25 s after a real hit (≥ 2.5 m/s).
- **Balls spin freely.** Unity limits a rigidbody's spin to 50 rad/s, which
  held the 6 cm steel ball to 1.55 m/s halfway down the ramp; `SoundBody`
  raises the limit to 1000 rad/s for balls.
- **Recording (diagnostics).** L in Play mode starts and stops a recording of
  every contact step to `ProceduralAudioDemo/Logs/procaudio_contacts.csv`: the
  speed and load sent, each object's status (why a roll or slide is silent),
  every impact, and each roll / slide instance's output level from FMOD's
  meter.

- **Warm-up.** A new pair's rolling and sliding tables take 0.5–1.5 s to
  build, and the plug-in keeps them for the whole run. At start the manager
  plays silent Speed-0 instances against the floor first, then the other
  fixed surfaces (walls, rug, steel plate, table, ramp), 6 at a time, each for
  1.5 s. Only one instance is queued for each set of tables. Objects and
  surfaces that share tables share it: a box slides on the same tables held
  or free, and the three cardboard boxes share theirs, as do the table and
  ramp (both varnished wood). So the scene needs 85 instances instead of 156:
  the floor, the walls (rough concrete), the rug, the steel plate, and the
  table and ramp each need their own 17. Selecting a floor warms only the
  tables it still lacks; a floor selected before costs nothing.
- **Coverings.** The rug and the steel plate lie on the floor (`liesOn`). Their
  colliders are thin, so an object on them also touches the floor below; such
  floor contacts inside a covering's footprint count as contacts with the
  covering. Before, every drop on the rug also played the floor's hard click.
  The rug is described as carpet on the concrete slab it lies on (Ground,
  concrete, 30 cm, Carpeted). Described as carpet on a wooden panel (the
  "Carpet (on wood)" floor), its drops boomed louder than drops on the bare
  floor.

The HUD counts the instances made, so churn shows up there.

To rebuild the scene from scratch, use **ProcAudio ▸ Build Impact Demo Scene**.
It overwrites the scene, including any hand edits.
