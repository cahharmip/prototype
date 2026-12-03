# Timelines

A timeline says what happens at which frame of a move: which clip plays, when a hitbox is on, when the body is
pulled toward the target, how fast it plays, when a state value (cancel window, armor) is on, when an effect plays.

## From file to running timeline

```mermaid
flowchart LR
  File["Timelines/&lt;actor&gt;/*.timeline<br/>clips + bars (data)"] --> TF["TimelineFile<br/>Check · Load · ToText"]
  TF --> TL["Timeline (Engine)<br/>frames, hit stop"]
  TL --> Anim["AnimationTimelineTrack<br/>clips, crossfade"]
  TL --> State["StateTimelineTrack&lt;bool&gt;<br/>hitbox bar, state value bar"]
  TL --> Speed["PlaySpeedTrack<br/>play-speed bar (wind-ups too)"]
  TL --> Interp["InterpolationTimelineTrack<br/>tracking bar → a registered motion"]
  TL --> Event["EventTimelineTrack<br/>vfx bar → an effect at the owner's feet"]
  Playlist["TimelinePlaylist (Component)<br/>plays one timeline, blends between"] --> TL
```

| Bar in the file / editor | Engine track | Bound to |
|---|---|---|
| clip | `AnimationTimelineTrack` | the body's clips |
| `hitbox` | `StateTimelineTrack<bool>` | an attack collider by id |
| `param` (state value) | `StateTimelineTrack<bool>` | a param of the state that plays the file |
| `playSpeed` | `PlaySpeedTrack` | the timeline's own speed |
| `tracking` | `InterpolationTimelineTrack` (or a held one) | a motion from `MotionRegistry` |
| `vfx` | `EventTimelineTrack` (fires once at the bar's start) | an effect in `Game/Assets/Vfx/` (`effect`, `offsetY`, `scale`), played through the owner's `VfxLibrary` |

`EventTimelineTrack` is also used by code (enemy attack beats, the Pose Task).

## Classes

```mermaid
classDiagram
  class Doc {
    displayName, length, loop
    vector~Clip~ clips
    vector~Track~ tracks
  }
  class Track {
    kind: Hitbox | Tracking | PlaySpeed | Param | Vfx
    id, start, end, note
    hitbox / tracking + reach / speed / param / effect + offsetY + scale
  }
  class Offer {
    the names an actor offers:
    hitboxes, clips, motions, params, vfx
  }
  class Bindings {
    animator, hitboxes, motions, params
    vfx(effect, offsetY, scale)
  }
  class MotionRegistry {
    Register(MotionDef)
    Find(id)
    IdsFor(turner)
  }
  class TimelinePlaylist {
    AddTimeline(t, name)
    Play(name) Replace(name, t)
    blend frames
  }
  Doc *-- Track
  Doc *-- Clip
  TimelineFile ..> Doc : Check / Load
  TimelineFile ..> Offer : checked against
  TimelineFile ..> Bindings : built with
  Bindings --> MotionRegistry
  TimelinePlaylist o-- Timeline
```

- **Who loads them:** the player's Tasks through `TaskTimelines` (each state names its files); the enemy in
  `Enemy.cpp` (every file in `Timelines/enemy/`). Both re-read a saved file before that timeline's next start.
- **Motions** (`Game/Actor/Motions/`): one file per motion plus one line in `MotionList.cpp`. Today: swipe,
  swipeLand, comboReach, hookReach, thrustReach, punchReach, closeReach, leapPull.
- **VFX bars:** `TimelineFile::VfxNames` lists the effect files, so the game and the editor accept the same names.
  `ActorBody` and `Enemy` bind `vfx` to the scene's `VfxLibrary` (`SetVfx`, set by `DemoScene`) and play at
  `VfxLibrary::AtFeet`, the same placement as the Director's `vfx.PlayAtSource`. Visual only: the fight logs don't change.
- **AttackHits** lists an attack's hitbox bars; the enemy's Director beats are placed from them
  (`EnemyAttackEvents`, `Tuning/enemy_attack_events.json`).
- **Still C++ timelines:** Dodge, Pose and Locomotion build theirs in their Task; the enemy's hurt, counter-hurt and
  idle are classes in `Game/Timeline/`.

## The timeline classes in C++

```mermaid
classDiagram
  class Timeline
  class ClipTimeline
  class OneShotTimeline
  class EnemyIdleTimeline
  class EnemyHurtTimeline
  class EnemyCounterHurtTimeline
  class TaskTimelines
  Timeline <|-- ClipTimeline
  Timeline <|-- OneShotTimeline
  Timeline <|-- EnemyIdleTimeline
  Timeline <|-- EnemyHurtTimeline
  Timeline <|-- EnemyCounterHurtTimeline
  TaskTimelines ..> Timeline : builds from the actor's .timeline files
```

- `ClipTimeline`: one clip, the whole of it (idle and run loops; a hurt that holds its last frame). The Tasks use it.
- `OneShotTimeline`: one clip once, held on its last frame (the enemy's death).
- `EnemyHurtTimeline` / `EnemyCounterHurtTimeline`: the hurt clip with the body reactions' clip track over its first
  frames; `EnemyIdleTimeline`: the enemy's idle. These three move to files with the enemy's port.
- `TaskTimelines`: the `.timeline` files one Task plays, built from its actor's folder.
