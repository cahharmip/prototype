# Enemy

The enemy is still a C++ class (`Game/GameObject/Enemy.cpp`). Its body (model, colliders, clips, HP, stagger) and its
attacks (`Timelines/enemy/*.timeline`) are data; its states and its choices are code. Moving the states into the
actor file with a C++ brain is the open S22d plan.

## States

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Strafing : target, cooldown running
  Idle --> Roaring : can attack (in range, cooldown over)
  Idle --> Approaching : cooldown over, too far
  Strafing --> Roaring : can attack
  Strafing --> Approaching : cooldown over, too far
  Approaching --> Attacking : within run-in distance (2.5 m)
  Roaring --> Attacking : roar clip done
  Attacking --> Strafing : attack timeline done
  Hurt --> Strafing : hurt timeline done
  Countered --> Strafing : timeline done
  PhaseBreak --> Strafing : hp refilled + target
  Dead --> [*]
  note right of Attacking
    Any state: PhaseBreak (hp 0 before the last phase), Dead (hp 0 in the
    last phase), Countered (a counter landed), Hurt (stagger broke, or
    Rage Mode / Fury hit)
  end note
```

Built with the engine's `StateMachine<State>` + `StateNode` and `AddAnyTransition` for PhaseBreak, Dead, Countered
and Hurt.

## Phases (the phase 2 mockup)

HP 0 before the last phase (`kPhases` = 2, a mockup number) is not death: the enemy enters `PhaseBreak` (hits stop
counting, attack boxes off, the hurt clip held at frame 10) and `DemoScene` plays the phase change. It ends with
`StatusResolver::RefillHp` (HP back to its max) and `Enemy::StartNextPhase`; HP 0 in the last phase is `Dead`.

```mermaid
sequenceDiagram
  participant S as StatusResolver
  participant E as Enemy
  participant D as DemoScene
  S->>E: hp 0 (the "enemy_down" Director row: freeze + shake)
  E->>E: PhaseBreak (hurt clip, held)
  D->>D: Flow PhaseChange: Finisher 0.6 s
  D->>E: Break: warp both to their spots, cut to a cinematic shot (1.0 s)
  D->>E: Burst: rage aura on, rage_burst, low front shot (0.5 s)
  D->>E: Roar: PlayPhaseRoar, FOV push, shake (until the roar ends)
  D->>S: RefillHp
  D->>E: StartNextPhase, SetTarget(player)
  D->>D: Release 0.9 s, then Playing
```

Enter / pad OPTIONS skips it (and the intro) to its end state. The steps are C++ (`DemoScene::UpdatePhaseChange`)
for the mockup only: they become a cutscene file played by one cutscene player, the intro too.

## Attacks

| File | Hits (timeline frames) | Wind-up bars (0.5×) | Own speed-ups |
|---|---|---|---|
| `attack` (swipe) | swipe 76–99 | none (a slow move already) | — |
| `attack_basic` | hookLeft 20–30, hookRight 58–68 | 10–20, 48–58 | — |
| `attack_pattern1` | punch 15–23, hookLeft 43–53, thrust 85–106 | 5–15, 33–43, 70–80 | thrustSnap 80–106 ×2.0 |
| `attack_pattern2` | punch 15–23, hookLeft 43–53, swipe 128–149 | 5–15, 33–43 | swipeSnap 128–154 ×2.0 |
| `attack_pattern3` | rightHand 36–52, leftHand 89–103, slam 139–153 | 26–36, 79–89, 122–132 | slamSnap 132–148 ×2.3 |

- The attack order cycles through the files (sorted by name); a run-in picks basic or pattern 1 at random (seeded
  in headless runs). T in the game repeats one chosen attack (`EnemyAttackTest`).
- Tracking bars (`hookReach`, `thrustReach`, `comboReach`, `swipeLand`, `punchReach`, `closeReach`, `swipe`) move
  the body toward the player during the wind-up; their reach numbers are on each bar.
- Director beats (`EnemyHitWindup`, `EnemyHitActive`, `EnemyImpact`, `EnemyAttackEnded`, `EnemyRoar`) are placed
  from the hits (`EnemyAttackEvents`, `Tuning/enemy_attack_events.json`).

## Reactions (`Tuning/enemy_reactions.json`)

`HitReaction::Push` turns the attacker → enemy direction toward the attack's side (left / right / straight, set per
attack) by `sideSwingDegrees`; `HitReaction::Read` splits that push into front / back / left / right weights and
blends the angle tables. `Enemy::ApplyModelBend` adds the rotation to the spine, chest and head after the animation
blend: it peaks in `hurtBendRiseFrames` and settles by `hurtBendFrames`.
