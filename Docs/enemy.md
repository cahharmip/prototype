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
  Dead --> [*]
  note right of Attacking
    Any state: Dead (hp 0), Countered (a counter landed),
    Hurt (stagger broke, or Rage Mode / Fury hit)
  end note
```

Built with the engine's `StateMachine<State>` + `StateNode` and `AddAnyTransition` for Dead, Countered and Hurt.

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
