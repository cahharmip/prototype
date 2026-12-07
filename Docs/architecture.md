# Architecture

## Projects

One solution today (`DirectXGameEngine.slnx`). The planned split (one solution per program, BadassData as the shared
contract) is in `reports/architecture_runin_vs_final.html`, not built yet.

```mermaid
flowchart LR
  Game["ProjectBadass.exe<br/>Game/Game.cpp"] --> GameCore["GameCore.lib<br/>all of Game/"]
  Game --> Engine["dx11-engine.lib<br/>Engine/"]
  Editor["BadassEditor.exe<br/>Editor/"] --> GameCore
  Editor --> Engine
  Editor -. "runs, to import FBX" .-> Converter["AssetConverter.exe<br/>Tools/AssetConverter (assimp)"]
  GameCore -. "Engine headers" .-> Engine
```

- `Engine/` is the core: window, device, the fixed 60 Hz loop (`Engine/Platform/Main.cpp` calls `CreateGame()`),
  GameObject + Component, renderer, animation, timelines and tracks, colliders, input, resources, ImGui.
- `Game/` is the fight: actors, the enemy, scenes, resolvers, camera, timelines read from files.
- `Editor/` edits the files the game reads. It links all of GameCore.lib today because it needs the file parsers and
  their checks (`Game/Actor/Runtime`, `Game/Actor/Body`, `Game/Timeline`).
- `Tools/AssetConverter` is the only place assimp lives: FBX in, `.anim` out.

## Folders

```mermaid
flowchart TB
  Game --> Actor["Actor/<br/>Runtime · Body · Tasks · Motions"]
  Game --> GameObject["GameObject/<br/>Enemy · EnemyAIController · Arena · HitReaction · StageMover"]
  Game --> Scene["Scene/<br/>DemoScene · TitleScene · resolvers · Director · ScreenFx"]
  Game --> Timeline["Timeline/<br/>TimelineFile · ActorTimelines · AttackHits · C++ timelines (the Tasks)"]
  Game --> Camera["Camera/<br/>MainCamera · LockOnRig · FramingLayer · CameraImpulses"]
  Game --> Events["Events/<br/>EventBus · Subscription · IEventListener · BusEvent"]
  Game --> Hud["Hud/<br/>HudGauges · GaugeView · HudLayout"]
  Game --> Data["Data/<br/>DataFile · DataReader · ISectionReader · DataProblems"]
  Game --> Cutscene["Cutscene/<br/>CutscenePlayer · CutsceneBars · CutsceneStage"]
  Game --> Assets["Assets/<br/>Actors · Timelines · Cutscenes · Tuning · Animations · Model · Vfx"]
```

## One frame (`DemoScene::Update`)

```mermaid
sequenceDiagram
  participant D as DemoScene
  participant A as ActorRuntime (player)
  participant E as ActorBody (enemy)
  participant ER as EventResolver
  participant SR as StatusResolver
  participant SD as ScenarioDirector
  D->>A: UpdateActors: input → behavior → Task
  D->>E: UpdateObjectsOnChannels: objects step on their GameTime channel
  D->>D: ResolveWalls, camera
  D->>ER: Resolve(colliders)
  ER-->>D: HitResults (each victim classifies its own hit)
  D->>SR: Resolve(hits)
  SR-->>D: StatusResults (HP, stagger, Rage written here only)
  D->>SD: Resolve(hits, damageEvents)
  SD->>SD: first matching cue row → actions on receivers
  D->>D: Director.Update, HitMotion, VFX, particles, ScreenFx, HUD
```

Why this order: every hit of the tick is collected before anything is decided, so a trade or a counter never
depends on which object updated first. Only the Status resolver writes stats; the Director only tells
receivers what to play. Signals posted this tick (damage signals) are read by the actors' rows on the next tick.
