# Cutscenes (`Game/Cutscene/`, `Game/Assets/Cutscenes/`)

A cutscene is a file (D-159): steps in order, an end state and a release. One C++ player plays any of them; what
happens is bars, each of a type registered by name. Two today: `intro.cutscene` (the player runs in, the boss drops
and roars) and `phase2.cutscene` (the boss's HP hit 0 in phase 1: it rises in a red burst, roars, back at full HP).

## One cutscene, from start to fight

```mermaid
flowchart LR
  Play["Play(name)<br/>step 0 starts"] --> Step["a step starts:<br/>its bars play once"]
  Step --> Wait{"its until holds?<br/>seconds · reached · clipDone · barsDone"}
  Wait -->|"not yet: running bars tick (fall)"| Wait
  Wait -->|yes| Next{"another step?"}
  Next -->|yes| Step
  Next -->|no| End["end state: the end bars<br/>(camera back, input back, HP …)"]
  Skip["Skip (Enter / pad OPTIONS)"] -.->|"later steps' placements settle,<br/>the skip bars, then"| End
  End --> Release["release: release.seconds"] --> Fight["the scene's flow: Playing"]
```

- **Each step has its own clock** (real seconds from the step's start), as the C++ steps it replaced had. Every second
  here is real time: a hit stop or slow motion never stretches a cutscene.
- **until:** `seconds`; `reached` (the player walked past his spot along the spots' line, or `timeoutSeconds`);
  `clipDone` (the enemy's current timeline finished); `barsDone` (every bar that takes time is done: the fall).
- **Skip = jump to the end state** with `release.skipSeconds` for its camera blends: a `place` bar a later step would
  have played still puts its actor there (Settle), then the file's `skip` bars, then the end bars. The release step
  still lasts `release.seconds`.

## The classes

```mermaid
classDiagram
  class CutscenePlayer {
    +Load()
    +Has(name) bool
    +SetStage(stage)
    +Play(name)
    +Update(dt) bool
    +Skip()
    +Stop()
    +InRelease() bool
  }
  class Cutscene {
    <<ISectionReader>>
    displayName
    steps: id, until, bars
    endBars, skipBars
    releaseSeconds, skipSeconds
  }
  class CutsceneStage {
    camera, player, enemy
    aura, vfx, status, playerScript
    playerSpawnPoint, enemySpawnPoint, releaseSeconds
  }
  class ICutsceneBar {
    <<interface>>
    +Read(bar) bool
    +Start(stage)
    +Update(stage, dt) bool
    +Settle(stage)
  }
  class CutsceneBars {
    +Make(type)
    +Types()
  }
  class PlaceBar
  class CameraShotBar
  class CameraReleaseBar
  class FovBar
  class ShakeBar
  class AuraBar
  class VfxBar
  class ActorClipBar
  class FallBar
  class DustBar
  class TargetBar
  class NextPhaseBar
  class PlayerControlBar
  CutscenePlayer *-- Cutscene : one per file
  CutscenePlayer --> CutsceneStage : plays on
  Cutscene *-- ICutsceneBar : steps, end, skip
  CutsceneBars ..> ICutsceneBar : makes by type
  ICutsceneBar <|-- PlaceBar
  ICutsceneBar <|-- CameraShotBar
  ICutsceneBar <|-- CameraReleaseBar
  ICutsceneBar <|-- FovBar
  ICutsceneBar <|-- ShakeBar
  ICutsceneBar <|-- AuraBar
  ICutsceneBar <|-- VfxBar
  ICutsceneBar <|-- ActorClipBar
  ICutsceneBar <|-- FallBar
  ICutsceneBar <|-- DustBar
  ICutsceneBar <|-- TargetBar
  ICutsceneBar <|-- NextPhaseBar
  ICutsceneBar <|-- PlayerControlBar
```

| Bar `type` | Tells | What it does |
|---|---|---|
| `place` | the actor's transform | at a spot (`forward` along the spots' line, `height`), facing the other spot. Settles on a skip |
| `cameraShot` | `MainCamera` | a cinematic shot: eye from `anchor` (a spot or an actor) `forward` / `right` / `height`, looking at an actor; `blendSeconds` 0 = a cut |
| `cameraRelease` | `MainCamera` | the lens back to its rest and the camera behind the player facing the enemy, over the release seconds |
| `fov`, `shake` | `MainCamera` | a FOV blend; a shake (seconds, amplitude, sustain, rampIn) |
| `aura` | `BodyAura` | an aura profile on an actor at a level |
| `vfx` | `VfxLibrary` | an effect at an actor's feet (`offsetY`, `scale`) |
| `actorClip` | `ActorBody` (enemy) | one of its timelines from the start; `letGo` first lets go of a held pose (its phase break) |
| `fall` | `ActorBody` (enemy) | drops under `gravity` until it lands; landing shakes the camera and leaves its dust. Done when landed |
| `dust` | `ActorBody` (enemy) | its landing dust (the slam ring, through the Director's `slam_landed` row) |
| `target` | `ActorBody` (enemy) | its target: the player or none |
| `nextPhase` | `StatusResolver`, `ActorBody` (enemy) | its HP back to its max (the Status resolver writes it), then its next phase |
| `playerControl` | the player's motor | `script` (input off: walk toward the enemy spot, or stand) or `player` (input back) |

- A new type is its own class plus one line in `CutsceneBars::Make`'s table. A type that takes the enemy's own calls
  names only `"enemy"`: the enemy is still a C++ class (its port is RF-4).
- A bar with a name it can't use (an actor, a spot) is left out with one warning; the rest of the file plays.
- `DemoScene` fills the stage (`SetUpCutscenes`, before the Director loads) and plays `intro` when a fight starts
  (not in a headless run).

## Who starts one

```mermaid
sequenceDiagram
  participant SR as StatusResolver
  participant D as ScenarioDirector
  participant CP as CutscenePlayer
  participant S as DemoScene
  SR->>D: damage event: died + phaseEnded (the enemy has a phase left)
  D->>CP: phase_line row: cutscene.Play("phase2")
  S->>S: flow: a cutscene plays → Flow::Cutscene
  S->>CP: Update(dt) every tick (Skip on Enter / OPTIONS)
  CP-->>S: done (release over) → Flow::Playing
```

- `phaseEnded` is the Status resolver's: the victim died and `IHitReceiver::GetPhasesLeft()` says it has a phase left.
  The enemy's phases are its actor file's `phases` section ([enemy.md](enemy.md)).
- The `phase_line` row matches the damage event alone: only an actor with a phase left produces it. (`enemy_down` names
  `victimActor: "enemy"`, which the enemy doesn't report yet, so that row never fires: as before this task.)
- The intro is started by the scene itself when a fight begins.
