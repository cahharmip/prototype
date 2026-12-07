# Feature map

A feature as the player or the designer sees it → the files that make it.

| Feature | Files |
|---|---|
| Move, lock-on | `Game/Actor/Tasks/LocomotionTask.cpp`, `Game/Actor/Body/BodyMotor.h`, `Game/Camera/LockOnRig.h` |
| Combo, leap, heavy | `Game/Actor/Tasks/StrikeTask.cpp`, `Timelines/player/{jab,cross,hook,leap,heavy1,heavy2}.timeline`, `Game/Actor/Motions/LeapPull.cpp` |
| Counter (knee + armor) | `Game/Actor/Tasks/CounterTask.cpp`, `Timelines/player/counter.timeline`, hit rule in `player.actor.json` |
| Dodge, perfect dodge | `Game/Actor/Tasks/DodgeTask.cpp`, the `dodging` state's reactions in `player.actor.json` |
| Adrenaline Rush | `adrenalineRush` effect in `player.actor.json`, `Game/Actor/Runtime/Effects.h`, `Game/Scene/BodyAura.h` |
| Fury Attack | `Game/Actor/Tasks/FuryStrikeTask.cpp`, `Timelines/player/fury_*.timeline`, `fury_started` row in `director.json` |
| Rage Mode | `rageMode` effect + `rageActivating` state in `player.actor.json`, `Game/Actor/Tasks/PoseTask.cpp`, `Game/Scene/RageGauge.h`, rage rows in `status.json` |
| Hurt, death | `Game/Actor/Tasks/HurtTask.cpp`, `Game/Actor/Tasks/DeathTask.cpp` |
| Damage, stagger, damage signals | `Game/Scene/StatusResolver.cpp`, `Tuning/status.json` |
| Hit stop, slow-mo, camera hits, VFX | `Game/Scene/ScenarioDirector.cpp`, `Tuning/director.json`, `Game/Scene/ScreenFx.cpp`, `Engine/Core/VfxLibrary.h` |
| World slow (Time Channel) | `Engine/Core/GameTime.h`, `time.WorldSlow` in `ScenarioDirector.cpp` |
| Enemy AI and attacks | `behavior` in `enemy.actor.json` (its states), `Game/Actor/Tasks/Enemy*Task.cpp`, `Game/GameObject/EnemyAIController.cpp` (its presses and picks), `Game/Actor/Body/TargetMoves.cpp` (run, strafe, turn), `Game/Actor/Body/ActorBodyParts.cpp` (its body's parts), `Timelines/enemy/*.timeline`, `Game/Actor/Motions/TargetTracking.cpp` |
| Enemy hit reactions | `Game/GameObject/HitReaction.cpp`, `Game/Actor/Body/BoneBend.cpp`, `Game/Actor/Body/BendRoles.cpp`, `Game/Actor/Body/BodyReactionSet.cpp`, `reactions` in `enemy.actor.json` |
| Pushback | `Game/GameObject/HitMotion.h`, `motion.Pushback` rows |
| Body sizes, walls, body push | `bodyRadius` / `bodyHeight` stats in each actor file, `Tuning/stage.json`, `Game/GameObject/ArenaMover.h`, `DemoScene::ArenaColliderOf`, `DemoScene::ResolveBodyPush` |
| Slow-mo look, hurt flash, hit VFX, embers | `Tuning/screen_fx.json` + `Game/Scene/ScreenFxTuning.h`, `Tuning/hit_vfx.json` + `Game/Scene/HitVfxTuning.h`, `arena.json` embers + `Game/Scene/EmberTuning.h` |
| HUD bars (hp, rage) | `Tuning/hud.json`, `Game/Hud/HudGauges.cpp`, `Game/Hud/GaugeView.h`, `Game/Events/EventBus.h`, `StatusResolver::Write` |
| VFX bar on a timeline (an attack's tell) | `Game/Timeline/TimelineFile.cpp` (`vfx` type), `Engine/Core/VfxLibrary.h` (`AtFeet`), `ActorBody::SetVfx`, Timeline tab **+ VFX** |
| Stage collision | `Game/GameObject/ArenaMover.h`, `Engine/Core/StaticCollisionMesh.h`, `Game/GameObject/Arena.h` |
| Camera | `Game/Camera/MainCamera.cpp`, `Game/Camera/FramingLayer.h`, `Game/Camera/CameraImpulses.h`, `Tuning/camera.json` |
| Intro, phase change (cutscenes) | `Game/Cutscene/CutscenePlayer.cpp`, `Game/Cutscene/CutsceneBars.cpp`, `Cutscenes/intro.cutscene`, `Cutscenes/phase2.cutscene`, the `phase_line` row in `Tuning/director.json` |
| Title screen, refused files | `Game/Scene/TitleScene.cpp`, `Game/Scene/ActorSpawner.h` |
| Headless test runs | `Engine/Core/Headless.h` (`--script --seed --log`); the window stays hidden (`Engine/Platform/Main.cpp`); `checks/golden.py` runs them all |
| Rendering look | `Engine/Core/Renderer.h`, `Engine/Core/PostProcess.h`, `Engine/Core/ShadowMap.h`, `Engine/Shader/` |
| Editor | `Editor/` (see [editor.md](editor.md)) |
| FBX import | `Editor/FbxImport.h`, `Tools/AssetConverter/main.cpp` |
