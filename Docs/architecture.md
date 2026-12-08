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
  Game --> GameObject["GameObject/<br/>Enemy · EnemyAIController · Arena · HitReaction · ArenaMover"]
  Game --> Scene["Scene/<br/>DemoScene · TitleScene · resolvers · Director · ScreenFx"]
  Game --> Timeline["Timeline/<br/>TimelineFile · ActorTimelines · AttackHits · C++ timelines (the Tasks)"]
  Game --> Camera["Camera/<br/>MainCamera · LockOnRig · FramingLayer · CameraImpulses"]
  Game --> Events["Events/<br/>EventBus · Subscription · IEventListener · BusEvent"]
  Game --> Hud["Hud/<br/>HudGauges · GaugeView · HudLayout"]
  Game --> Data["Data/<br/>DataFile · DataReader · ISectionReader · DataProblems"]
  Game --> Cutscene["Cutscene/<br/>CutscenePlayer · CutsceneBars · CutsceneStage"]
  Game --> Assets["Assets/<br/>Actors · Timelines · Cutscenes · Tuning · Animations · Model · Vfx"]
```

## Fight start (`DemoScene::Init`)

Also a list of one-system steps (D-208):

```mermaid
flowchart LR
  E[InitEffects<br/>particles, VFX, ScreenFx, aura] --> C[InitCamera] --> K[InitSkybox] --> A[InitArena]
  A --> SL[StatusResolver Load] --> SP[SpawnActors<br/>player, enemy] --> CK[StatusResolver CheckActors]
  CK --> CC[ConnectCamera] --> CE[ConnectEnemy] --> CU[SetUpCutscenes] --> D[InitDirector]
  D --> T[InitTestTools] --> H[InitHud] --> F[StartFlow<br/>intro or play]
```

## One frame (`DemoScene::Update`)

`Update` is a list of steps, one call per line; each step works on one system (S-13, D-208).

```mermaid
sequenceDiagram
  participant D as DemoScene
  participant A as ActorRuntime (each actor)
  participant B as bodies (GameTime channels)
  participant C as MainCamera
  participant ER as EventResolver
  participant SR as StatusResolver
  participant SD as ScenarioDirector
  D->>D: UpdateTestTools: headless forced attack, look-dev, F1, repeat-attack key
  D->>A: UpdateBehaviors: input → behavior → Task (nothing moves: Tasks hand moves / turns to their BodyMotor)
  D->>B: ApplyDecidedMoves: every body takes the move its Tasks decided
  D->>B: UpdateBodies: objects step on their GameTime channel
  D->>D: ResolveArenaWalls: body push, arena walls
  D->>C: UpdateCamera
  D->>D: FadeBodiesNearCamera: mesh fades
  D->>ER: ResolveHits: Resolve(colliders)
  ER-->>D: HitResults (each victim classifies its own hit)
  D->>SR: DecayMeters(actors), Resolve(hits)
  SR-->>D: DamageEvents (HP, stagger, Rage written here only)
  D->>SD: Resolve(hits, damageEvents)
  SD->>SD: first matching cue row → actions on receivers
  D->>SD: UpdateDirector
  D->>D: UpdateHitMotion, UpdateEffects (embers, aura, VFX, particles, ScreenFx, rage gauge)
  D->>D: UpdateFlow, FinishTick (headless log line, scene change)
```

Why this order: every hit of the tick is collected before anything is decided, so a trade or a counter never
depends on which object updated first. Only the Status resolver writes stats; the Director only tells
receivers what to play. Signals posted this tick (damage signals) are read by the actors' rows on the next tick.
