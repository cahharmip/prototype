# Data files (`Game/Assets/`)

Most files are still read strictly: an unknown key, a wrong type or a value out of range refuses the whole file
with one message listing every problem. The files moved to `DataFile` (below) are read the forgiving way instead;
they are marked **DataFile** in the table. The rest move over file by file.

## The fight's tuning, one file per owner

`FightTuning` is the one shared object the fight and the look-dev scene hold (what you tune in one, the other
shows); it holds four parts and each reads and saves its own file. A body's size is not one of them: it is each
actor's `bodyRadius` / `bodyHeight` stats (the stage, the pushbox and the camera fade all use it).

```mermaid
classDiagram
  class FightTuning {
    Load()
    Save()
  }
  class ScreenFxTuning { screen profiles, hurt flash }
  class HitVfxTuning { rows by hit weight, sparkEmissive }
  class EmberTuning { embers }
  class ArenaCollisionTuning { isOn, stepHeight, skin, maxSlides }
  FightTuning *-- ScreenFxTuning : screen_fx.json
  FightTuning *-- HitVfxTuning : hit_vfx.json
  FightTuning *-- EmberTuning : arena.json embers
  FightTuning *-- ArenaCollisionTuning : stage.json
  ScreenFx ..> ScreenFxTuning : plays
  ScenarioDirector ..> HitVfxTuning : VFX actions
  ArenaMover ..> ArenaCollisionTuning : sweeps
  DemoScene ..> EmberTuning : UpdateEmbers
```

- Each part is an `ISectionReader`: its own file through `DataFile` (a wrong value is a warning, the rest is used).
- The four were one `fight.json`. A part whose own file is missing is read from an old `fight.json` once (logged per
  part), and the next Save writes its own file; the old file's `player` / `enemy` body sizes are not read (actor stats).
- Save writes `arena.json` back with only its `embers` replaced, its hidden parts kept.
- `DemoScene::ArenaColliderOf` builds each fighter's body cylinder from its stats; a height that doesn't stand 0.1 m clear
  of the stage's step is raised (logged), or the walls would not stop that body.

## Camera numbers: camera.json (`Game/Camera/`)

```mermaid
classDiagram
  class CameraTuning {
    <<ISectionReader>>
    +Load(path) bool
    +Read(file)
    view : fov, start pitch, enter blend
    freeOrbit : look speeds, distance, pitch limits
    followDamping : pivot, angle, distance springs
    collision : spring arm
    occlusionFade : body dither distances
    counterImpact · counterShot
    eventFocus · dodgeZoom
    shake : noise · sideKick : spring
    framing · composer · springs · drift
    kicks · framingProfiles
  }
  class MainCamera {
    +LoadTuning(path) bool
    -ApplyStartView()
    runtime state only: timers, velocities, targets
  }
  class LockOnRig
  class FramingLayer
  class CameraImpulses
  ISectionReader <|-- CameraTuning
  DataFile ..> CameraTuning : root reader
  MainCamera *-- CameraTuning : m_tuning
  MainCamera ..> LockOnRig : framing, composer
  MainCamera ..> FramingLayer : framingProfiles
  MainCamera ..> CameraImpulses : kicks, drift
```

- Every camera number is in `camera.json`; `MainCamera` keeps only what changes while it runs (timers, spring
  velocities, the arm's cap, who to look at). The struct defaults in `CameraTuning` are the shipped values, so a key the
  file leaves out changes nothing.
- A file that can't be read at all keeps the last good numbers (a reload while tuning never swaps the camera under
  the player); a value outside its range is clamped with a warning. A framing key list that isn't in gap order, or
  composer zones that don't nest (dead < soft <= hard), fall back to the shipped ones with a warning.
- The first successful load sets the start view (pitch, lens); a reload never turns the running camera.
- The F1 camera sliders edit this run's `CameraTuning`; "Reload camera.json" drops them.

## Reading a file: DataFile (`Game/Data/`)

The game's part of BadassData: one reader every file kind uses. It knows a file's current version, the steps that
convert older versions, and which reader fills which section.

```mermaid
classDiagram
  class DataFile {
    kind, currentVersion
    AddConversion(fromVersion, conversion)
    AddSection(name, reader)
    SetRootReader(reader)
    Load(path) bool
    LoadText(text, source, problems) bool
  }
  class ISectionReader {
    <<interface>>
    Read(section)
  }
  class DataReader {
    Number / Whole / Text / Flag / Color
    Child(key) / Items(key) / Items()
    Finish(): unknown keys
  }
  class DataProblems {
    errors
    warnings
    Log(source)
  }
  DataFile --> ISectionReader : hands each section to its reader
  ISectionReader ..> DataReader : reads with
  DataReader --> DataProblems : adds to
  DataFile --> DataProblems : logs
```

```mermaid
flowchart TB
  F[("a file")] --> P{"JSON object?"}
  P -->|no| E["error: nothing in it is used"]
  P -->|yes| V{"version (missing = 1)"}
  V -->|older| C["convert one step per version<br/>(a missing step = error)"]
  V -->|newer| W1["warning, read what this game knows"]
  V -->|same| S
  C --> S
  W1 --> S
  S["each section to its reader<br/>(missing section = read as empty)"] --> K{"each key"}
  K -->|asked for| R["read it: wrong type = warning, default kept<br/>out of range = warning, clamped"]
  K -->|missing| D["the field keeps its default"]
  K -->|not asked for| U["warning: unknown key, ignored"]
```

- The keys a reader asks for are the known keys: there is no second list of keys to keep in step. A reader warns
  about the rest when it goes out of scope.
- A new section = a new reader + one `AddSection` line; a new version = one `AddConversion` line (never changed once
  added). `DataFile` itself does not change.
- A missing key keeps the field's default (its member initializer); file-side descriptors (name, unit, range,
  default next to the value) come with the actors' stats.
- Errors (the file is not used) only for: cannot open, not a JSON object, no conversion step. Everything else is a
  warning and the rest of the file is read. Both go to the log in one block per file.

| File | What it holds | Read by | Written by |
|---|---|---|---|
| `Actors/*.actor.json` | body, stats, reactions (push, bone bend), phases, holds, neck twist, tracking, controller and ground slam (the enemy), effects, signals, input actions, behavior states, hit rules, stagger rows, counter box rows, damage reactions | `ActorFile`, `ActorSpawner`, `Enemy` (phases), `NeckTwist`, `TimelineFreezes`, `GroundSlam`, `TargetMoves`, `EnemyAIController` | Actor tab (Settings card: those sections and every state's Task tuning) |
| `Timelines/<actor>/*.timeline` | clips + bars of one move | `TimelineFile` (Tasks, `ActorBody`) | Timeline tab |
| `Cutscenes/*.cutscene` | steps + bars, end state, release, skip (the intro, the phase change) (**DataFile**) | `CutscenePlayer` | by hand |
| `Tuning/status.json` | attack rows, hit type rows, Rage gains, damage signals | `StatusResolver` | by hand |
| `Tuning/director.json` | slow-motion numbers, contact, cue rows | `ScenarioDirector` | by hand |
| `Tuning/screen_fx.json` | screen profiles (slow-mo look), hurt flash (**DataFile**) | `ScreenFxTuning` | F1 panel save |
| `Tuning/hit_vfx.json` | hit VFX and splash per hit weight, spark brightness (**DataFile**) | `HitVfxTuning` | F1 panel save |
| `Tuning/stage.json` | how bodies meet the arena: on, step height, skin, slides (**DataFile**) | `ArenaCollisionTuning` | F1 panel save |
| `Tuning/camera.json` | every camera number: start view, free orbit, follow springs, spring arm, fade, counter, focus, dodge zoom, shake, kicks, lock-on framing / composer (**DataFile**) | `CameraTuning` | by hand |
| `Tuning/enemy_attack_events.json` | the Director steps around enemy hits | `EnemyAttackEvents` | by hand |
| `Tuning/enemy_attack_test.json` | the repeat-one-attack test key | `EnemyAttackTest` | by hand |
| `Tuning/aura.json` | Rush and Rage aura looks | `BodyAura` | by hand |
| `Tuning/rage_gauge.json` | the HUD Rage bar look (**DataFile**) | `RageGauge` | by hand |
| `Tuning/hud.json` | the HUD gauges: which actor's stat, where, what colour, frame (**DataFile**) | `HudLayout` | by hand |
| `Tuning/arena.json` | arena parts hidden from render / collision; `embers` (**DataFile**) | `Arena`, `EmberTuning` | by hand; F1 panel save (`embers` only) |
| `Tuning/test_modes.json` | tester switches | `TesterModes` | by hand |
| `Look/*.look.json` | lighting, post-process, presets | `Renderer` (`LookProfile`) | look-dev panel |
| `Materials/*.mat.json` | per-model materials | `MaterialFile` | look-dev panel |
| `Vfx/*.vfx.json`, `vfx_atlas.json`, `vfx_settings.json` | particle effects | `VfxLibrary` | by hand |
| `Model/*.model`, `Animations/**/*.anim` | meshes, skeletons, clips (binary) | `ResourceManager`, `AssetCache` | AssetConverter |
