# Data files (`Game/Assets/`)

Every file is read strictly: an unknown key, a wrong type or a value out of range refuses the whole file with one
message listing every problem.

| File | What it holds | Read by | Written by |
|---|---|---|---|
| `Actors/*.actor.json` | body, attributes, effects, events, input actions, behavior states, hit rules | `ActorFile`, `FightCast` | Actor tab |
| `Timelines/<actor>/*.timeline` | clips + bars of one move | `TimelineFile` (Tasks, `Enemy`) | Timeline tab |
| `Tuning/status.json` | attack rows, hit type rows, Rage gains, verdict events | `StatusResolver` | by hand |
| `Tuning/director.json` | slow-motion numbers, contact, cue rows | `ScenarioDirector` | by hand |
| `Tuning/fight.json` | stage sizes, screen profiles, hit VFX, sparks | `FightTuning` | F1 panel save |
| `Tuning/camera.json` | lock-on composer, framing, springs, kicks | `CameraTuning` | by hand |
| `Tuning/enemy_reactions.json` | flinch time, bend frames, lean / head / twist tables | `HitReaction`, `Enemy` | by hand |
| `Tuning/enemy_attack_events.json` | the Director beats around enemy hits | `EnemyAttackEvents` | by hand |
| `Tuning/enemy_attack_test.json` | the repeat-one-attack test key | `EnemyAttackTest` | by hand |
| `Tuning/aura.json` | Rush and Rage aura looks | `BodyAura` | by hand |
| `Tuning/rage_gauge.json` | the HUD Rage bar look | `RageGauge` | by hand |
| `Tuning/hud.json` | the HUD gauges: which actor's stat, where, what colour, frame | `HudLayout` | by hand |
| `Tuning/arena.json` | arena parts hidden from render / collision | `Arena` | by hand |
| `Tuning/test_modes.json` | tester switches | `TesterModes` | by hand |
| `Look/*.look.json` | lighting, post-process, presets | `Renderer` (`LookProfile`) | look-dev panel |
| `Materials/*.mat.json` | per-model materials | `MaterialFile` | look-dev panel |
| `Vfx/*.vfx.json`, `vfx_atlas.json`, `vfx_settings.json` | particle effects | `VfxLibrary` | by hand |
| `Model/*.model`, `Animations/**/*.anim` | meshes, skeletons, clips (binary) | `ResourceManager`, `AssetCache` | AssetConverter |
