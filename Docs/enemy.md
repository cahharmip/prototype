# Enemy

The enemy is still a C++ class (`Game/GameObject/Enemy.cpp`). Its body (model, colliders, clips, HP, stagger) and
every timeline it plays (`Timelines/enemy/*.timeline`: its attacks, and idle, death, hurt, countered, run, strafe_left,
strafe_right, roar_once for its states) are data; its states and its choices are code. The hurt and countered files
play the body reactions with a `bodyReaction` bar ([timeline.md](timeline.md)). Moving the states into the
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

## Reactions (the actor file's `reactions` section)

`HitReaction::Push` turns the attacker → enemy direction toward the attack's side (left / right / straight, set per
attack) by `reactions.push.sideSwingDegrees`; that push is also the hit's `direction` (the Director's knockback). The
enemy keeps the last blow (push + the way it faced) and, when the verdict says how it takes it (flinch, hurt,
countered), starts its body reactions from it (`BodyReactionSet`). Today the only one is the bone bend.

```mermaid
classDiagram
  class IActorBodyReaction {
    <<interface>>
    Read(section)
    Start(blow, kind)
    Apply(frame)
    ApplyClip(skeleton, kind, progress)
    ClipFrames(kind)
  }
  class BodyReactionSet {
    sideSwingDegrees
    reactions (file order)
    Load(actorFile)
    CreateReaction(id)$
  }
  class BoneBend {
    kinds: flinch seconds, hurt frames + riseFrames, countered frames
    bones: bone, role, share, degrees by direction
  }
  class BendRoles {
    tip, twist, snap
    Find(id)
  }
  ISectionReader <|-- IActorBodyReaction
  IActorBodyReaction <|.. BoneBend
  BodyReactionSet *-- IActorBodyReaction
  BoneBend --> BendRoles : each bone's role
  Enemy *-- BodyReactionSet
```

```mermaid
sequenceDiagram
  participant E as Enemy
  participant S as BodyReactionSet
  participant B as BoneBend
  participant T as hurt / countered clip track
  E->>E: hit lambda: push (sideSwingDegrees), keep the blow
  E->>S: verdict read: Start(blow, flinch / hurt / countered)
  S->>B: Start: HitReaction::Read → the lean for that kind
  T->>S: ApplyClip(kind, progress) at the clip's frame (holds with the clip)
  S->>B: Pose the listed bones, in file order
  E->>S: every update: Apply(frame) (flinch: its own clock, held by a hit stop)
```

- **A bone's role** is the kind of turn it does: `tip` (lean the way the blow carries it), `twist` (turn about the
  vertical with a side blow), `snap` (both, by the side and front / back shares). Each bone has its own degree table
  (front / back / left / right × flinch / hurt / countered), blended by the blow's direction weights, times its `share`.
- The flinch runs on its own clock (game seconds, held by a hit stop, not by the Fury or counter holds) and stops as
  soon as a reaction clip (hurt, countered, death) owns the bones. Hurt and countered are driven by their clip's track,
  so they hold with the clip; when the clip ends its track clears every offset.
- **A new reaction** (a physical hit reaction) is a class that implements `IActorBodyReaction`, one line in
  `BodyReactionSet.cpp`'s list and a key in the actor file's `reactions`. A key nobody registered is a warning.
