# Enemy

The enemy is an actor like the player: its body is an `ActorBody` (`Game/Actor/Body/ActorBody.h`, its enemy parts in
`ActorBodyParts.cpp`), switched on by its file's own sections. Its body (model, colliders, clips, HP, stagger),
every timeline it plays (`Timelines/enemy/*.timeline`: its attacks, and idle, death, hurt, countered, run, strafe_left,
strafe_right, roar_once for its states) and its states are data: its states are the `behavior` of
`enemy.actor.json`, the same runtime as the player's ([actor.md](actor.md)), driven by its
AI controller's presses. The hurt and countered files play the body reactions with a `bodyReaction` bar
([timeline.md](timeline.md)). Its Tasks drive its `ActorBody` (one with a `controller`). Since RF-4c-8b its actor is in
`DemoScene::m_actors` with the player's and steps on the same path (`UpdateBehaviors`).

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

### In its actor file

The diagram above is what `behavior.layers[0]` of `enemy.actor.json` does. File order is priority order: the first
state whose rows all hold is entered. Each state lets only its own next states in, through bool params the next
state's rows ask for (`current: canRoar` …); the four reactions take it from any state through the `fight` group's
`counterable` / `hurtable` (Countered and Hurt turn them off for themselves). `initial` is Idle, `fallback` (where an
`exitGuard` goes) is Strafing.

| State (id) | Task | Rows (all must hold) | Leaves by |
|---|---|---|---|
| dead | EnemyDeath | signal Down, not PhaseLeft | never (final) |
| phaseBreak | EnemyPhaseBreak | signal Down, signal PhaseLeft | exit: not Down, engage held |
| countered | EnemyCountered | signal CounterReleased, not Down, current counterable | exit: task done |
| hurt | EnemyHurt | signal Staggered, not Down, current hurtable | exit: task done |
| idle | EnemyIdle | current canIdle, not engage held | the rows of a next state |
| roaring | EnemyRoar | current canRoar, roar pressed | the rows of a next state |
| approaching | EnemyApproach | current canApproach, engage held, approach pressed | the rows of a next state |
| runInStrike (Attacking) | EnemyAttack | current canRunInStrike, strike pressed | exit: task done |
| roarStrike (Attacking) | EnemyAttack | current canRoarStrike, task done (the roar), engage held | exit: task done |
| strafing | EnemyStrafe | current canStrafe, engage held, not approach pressed | the rows of a next state |

- **Who presses what:** its AI controller presses `engage` (held while it has a target), `roar`, `approach` and
  `strike` every tick (see Decisions below). Its body posts `Down`, `PhaseLeft` and `CounterReleased` on its own
  board every tick they hold (tick lifetime); "Staggered" is posted by its damage reactions (below).
- **Where it steps:** in `UpdateBehaviors`, with the player, before any body updates (RF-4c-8b). Nothing moves while
  they decide (RF-12): a Task moves and turns its body through its `BodyMotor` (`MoveTo`, `TurnTo`, its own pose from
  `GetPosition`, `GetYaw`), and `ApplyDecidedMoves` moves every body after all have decided, so both read the other's position
  from last tick. While a Fury holds it, its behavior gets no time (`Actor::BodyHooks::bodyTime`, the freezes' `BodyTime`). Its body's damage reactions run first, in `BeforeBehavior`. Its body then updates its
  components in the order they were added, so its colliders follow this tick's pose.
- The Attacking state is two leaves (an OR is two states): after a run-in, or after a roar. Both are named Attacking.
- **Its moves** (run forward, strafe round the target, turn toward it at most `Track deg/frame`) are `TargetMoves`
  (`Game/Actor/Body/TargetMoves.h`): body moves any actor's Tasks can use, every step through the one ArenaMover.
- **Its neck** turns back while a tracking window turns its body, so its face stays on the target, then eases back
  after the lock: `NeckTwist`, numbers in its file's `neckTwist` section (bone, axis, share, return speed).
- **What its body asks its state** is the current state's bool params (on the `fight` group, off by default):
  `reactionClip` (dead, hurt, countered: the bend eases with the clip), `timeUnderFury` (hurt, phaseBreak: its parts
  get time under a Fury hold), `attackBoxesOff` (phaseBreak). The roaring state posts the signal "Roared" to the Director on
  enter; director.json's `enemy_roared` row shakes the camera (D-209). Its state's
  name for the logs and the Director's `victimState` is the behavior state's `name`. There is no C++ state enum.
- **Its numbers are its file's, edited in the editor's Actor tab, Settings card (D-200):** `tracking` (turn per tick,
  wind-up yaw offset), `controller` (attack range, cooldown, run-in distance), `neckTwist`, `holds`, `groundSlam`,
  `phases`, and its states' Task tuning (Approaching `runSpeed`, Strafing `speed` / `flip`). The F1 Enemy panel keeps
  only test tools and read-outs (Next attack, Test slam ring, Test flinch, the stagger points, the bend panel).
- **What it does with a damage signal** (`Game/Actor/Body/DamageReactions.h`): its file's `damageReactions`, read at the
  start of its update. `Countered` starts the countered bend and the counter hold; `StaggerBroke` (unless it is
  Countered: its `counterable` param) posts "Staggered", starts the hurt bend, and plays the hurt clip again when it is
  already in it (its `hurtable` param is false there); `Flinched` starts the flinch.
- **Its holds** (`Game/Actor/Body/TimelineFreezes.h`): the counter hold (frozen on its attacking frame until the Director lets
  go, at most `counterMaxFrames`) and the Fury hold (no time for its parts while another actor's Fury runs). Attack
  boxes stay off under both. Numbers: its file's `holds` section. Both parts are generic body parts: the player's
  ActorBody takes them when the enemy becomes an ActorBody (4c-8).
- **Its attack boxes** (`Game/Actor/Body/AttackBoxes.h`): every box its timeline opens is a new attack id (each hit of
  a combo can land) and is placed at once. Its counter box is on while its file's `counterBoxConditions` rows hold (its
  `attacking` param) and it is alive (`ActorBody::SetCounterBoxes`).
- **Its slam** (`Game/Actor/Body/GroundSlam.h`): its file's `groundSlam` names the box (`slam`) whose opening meets
  the ground: the Director hears `SlamLanded` there and a dust ring rolls out as wide as that box; the cutscene's
  landing dust is the same call. Every number of the dust is in that section.
- **Its phases** (`Game/Actor/Body/BodyPhases.h`): its file's `phases` (count, the break clip's hold frame); at its
  phase line it plays the break clip, holds at `breakHoldFrame` until a cutscene lets go; the cutscene plays its clips on
  it and starts the next phase.
- **Its attacks** (`Game/Actor/Body/AttackSet.h`): every timeline file in its folder that its states don't play,
  loaded into its playlist by name (a refused file is a one-frame stand-in), with the Director's steps on them
  (`EnemyAttackEvents`). While it runs, `enemy_attack_test.json` sets how often the files' save times are checked (a
  saved file plays from that attack's next start) and the repeat key (every pick is the next attack by name).

```mermaid
classDiagram
  class ActorBody {
    the enemy's: controller, timelines, parts
    BindParts(problems)
    Update(deltaTime)
    StateParamOn(paramId)
  }
  class EnemyTask {
    <<Task>>
    Bind(actor): its ActorBody with a controller
    ReadTimeline(tuning, key)
  }
  class EnemyIdleTask
  class EnemyStrafeTask
  class EnemyApproachTask
  class EnemyRoarTask
  class EnemyAttackTask
  class EnemyCounteredTask
  class EnemyHurtTask
  class EnemyDeathTask
  class EnemyPhaseBreakTask
  class NeckTwist {
    Tuning: bone, axis, share, returnDegreesPerSecond
    Read(actorFile)
    Keep()
    Twist(degrees)
    Update(skeleton, deltaTime)
  }
  Component <|-- NeckTwist
  ActorBody *-- NeckTwist : component, its file's neckTwist (its face stays on the target)
  class TimelineFreezes {
    Tuning: counterMaxFrames, furyFreezeFrames
    Read(actorFile)
    StartCounterFreeze(playlist)
    EndCounterFreeze(playlist)
    FreezeForFury(playlist)
    EndFuryFreeze(playlist)
    AfterUpdate(playlist, attackBoxes, getsTimeUnderFury)
    HitStopped(playlist)
  }
  class DamageReactions {
    Bind(actor, body, problems)
    Run(board)
  }
  Component <|-- TimelineFreezes
  ActorBody *-- TimelineFreezes : component on every body (counter and Fury holds, its clock)
  class AttackBoxes {
    Set(boxes)
    NewAttack()
    GetAttackId()
    AfterTimeline(opened)
  }
  class GroundSlam {
    Tuning: box, signal, color, ringPoints, bursts
    Read(actorFile)
    Land(center, feetY, radius, inbox, source): posts SlamLanded (position, radius)
    EmitRing(particles, ground, radius): the Director's sparks.SlamRing calls it
  }
  ActorBody *-- AttackBoxes : its attack colliders
  class AttackSet {
    NamesOf(actorId, stateTimelines)$
    Load(actorId, names, bindings, playlist, post)
    UseReloaded(name)
    Update(deltaTime): watches its files
    CycleRepeat()
    GetRepeatKey()
  }
  Component <|-- AttackSet
  ActorBody *-- AttackSet : component when its file has state timelines (its attack timelines)
  class BodyPhases {
    Read(actorFile)
    GetPhasesLeft()
    AtPhaseLine(isDead)
    EnterBreak(playlist, timeline)
    HoldBreakPose(playlist, timeline)
    PlayCutsceneClip(playlist, timeline, letGo)
    StartNext(playlist)
  }
  ActorBody *-- BodyPhases : its phases
  Component <|-- GroundSlam
  ActorBody *-- GroundSlam : component, its file's groundSlam
  ActorBody *-- DamageReactions : its file's damageReactions
  DamageReactions ..> Actor : reads damageReactions, rows, posts
  ActorBody --> Actor : its behavior, input actions, board
  Task <|-- EnemyTask
  EnemyTask <|-- EnemyIdleTask
  EnemyTask <|-- EnemyStrafeTask
  EnemyTask <|-- EnemyApproachTask
  EnemyTask <|-- EnemyRoarTask
  EnemyTask <|-- EnemyAttackTask
  EnemyTask <|-- EnemyCounteredTask
  EnemyTask <|-- EnemyHurtTask
  EnemyTask <|-- EnemyDeathTask
  EnemyTask <|-- EnemyPhaseBreakTask
  EnemyTask --> Enemy : drives
```

## One body tick (`ActorBody::Update`)

A list of steps, one call per line, each on one part of the body (S-13, D-208). The behavior already ran this tick
(`UpdateBehaviors`); its damage reactions ran before it, in `BeforeBehavior`.

```mermaid
sequenceDiagram
  participant B as ActorBody
  participant F as TimelineFreezes
  participant C as components
  participant A as AttackBoxes
  B->>B: read timeUnderFury, attackBoxesOff (the state's params)
  B->>C: GameObject::Update(body time from the freezes): pose, then colliders
  B->>F: UpdateFreezes: Fury / counter holds, a counter freeze that ran out ends
  B->>A: UpdateAttackBoxes: off while the state says so, a new attack per box opening
  B->>B: UpdateCounterBoxes, NeckTwist.Update, ApplyBodyReactions, AttackSet.Watch
```

## Phases (its actor file's `phases`)

HP 0 before the last phase is not death: the enemy enters its "PhaseBreak" state (hits stop counting, attack boxes off, the hurt
clip held at `phases.breakHoldFrame`). The Director's `phase_line` row plays `phase2.cutscene`
([cutscene.md](cutscene.md)), whose end state refills its HP (`StatusResolver::RefillHp`) and calls
`ActorBody::StartNextPhase`; HP 0 in the last phase is `Dead`. `phases.list` holds one entry per phase (2 today).

```mermaid
sequenceDiagram
  participant S as StatusResolver
  participant E as ActorBody (enemy)
  participant D as ScenarioDirector
  participant C as CutscenePlayer
  S->>D: damage event died + phaseEnded (GetPhasesLeft() > 0)
  D->>C: phase_line row: cutscene.Play("phase2")
  E->>E: PhaseBreak (hurt clip, held)
  C->>E: break: both placed on their spots, a cut (1.0 s)
  C->>E: burst: rage aura, rage_burst, dust, low front shot (0.5 s)
  C->>E: roar: actorClip roar_once letGo, FOV push, shake (until the roar ends)
  C->>S: end: nextPhase (RefillHp, then StartNextPhase), target the player, camera back
```

Enter / pad OPTIONS skips it (and the intro) to its end state.

## Attacks

| File | Hits (timeline frames) | Wind-up bars (0.5×) | Own speed-ups |
|---|---|---|---|
| `attack` (swipe) | swipe 76–99 | none (a slow move already) | — |
| `attack_basic` | hookLeft 20–30, hookRight 58–68 | 10–20, 48–58 | — |
| `attack_pattern1` | punch 15–23, hookLeft 43–53, thrust 85–106 | 5–15, 33–43, 70–80 | thrustSnap 80–106 ×2.0 |
| `attack_pattern2` | punch 15–23, hookLeft 43–53, swipe 128–149 | 5–15, 33–43 | swipeSnap 128–154 ×2.0 |
| `attack_pattern3` | rightHand 36–52, leftHand 89–103, slam 139–153 | 26–36, 79–89, 122–132 | slamSnap 132–148 ×2.3 |

- After a roar the next attack is the cycle's (swipe, pattern 1, 2, 3); a run-in picks basic or pattern 1 at random
  (seeded in headless runs). T in the game repeats one chosen attack (`EnemyAttackTest`). Both picks are the
  controller's (below).
- Tracking bars (`hookReach`, `thrustReach`, `comboReach`, `swipeLand`, `punchReach`, `closeReach`, `swipe`) move
  the body toward the player during the wind-up; their reach numbers are on each bar.
- Director steps (`EnemyHitWindup`, `EnemyHitActive`, `EnemyImpact`, `EnemyAttackEnded`, `EnemyRoar`) are placed
  from the hits (`EnemyAttackEvents`, `Tuning/enemy_attack_events.json`).

## Decisions (`EnemyAIController`)

The controller decides and never moves the body (D-177, the Pawn / Controller split). It presses the enemy's input
actions for its behavior's rows (`PressActions`, every tick before the behavior steps), and its states' Tasks ask it
for the picks. It is plugged in as its actor's `controller` (`Actor::controller`), so the enemy's behavior step
is the same `Actor::Tick` as the player's; its body's posts (Down, PhaseLeft, CounterReleased) are its
`beforeBehavior`.

```mermaid
classDiagram
  class EnemyAIController {
    Tuning: attackRange, cooldownSeconds, runInDistance, forcedAttack
    GetCycleAttacks()$
    GetRunInAttacks()$
    RunCooldown(deltaTime)
    RestartCooldown()
    CooldownOver() bool
    WantsRoar(distance) bool
    ReachedRunIn(distance) bool
    PickStrafeSide() float
    PickRunInAttack() string
    PickCycleAttack() string
    ForceNextAttack(name)
    SetRepeatAttack(name)
    BindActions(input, problems)
    PressActions(input, hasTarget, distance)
  }
  ActorBody *-- EnemyAIController : asks
```

| It presses | When |
|---|---|
| `engage` (held) | it has a target |
| `roar` | a target, cooldown over and within `attackRange` |
| `approach` | cooldown over |
| `strike` | the target within `runInDistance` |

| A Task asks | Controller answers |
|---|---|
| Idle / Strafing update | `RunCooldown` (restarted when an attack, a hurt or a countered ends, and at a new phase) |
| Strafing starts: which side? | `PickStrafeSide`: random, one draw |
| Approaching starts / Roaring starts: which attack? | `PickRunInAttack` (one random draw) / `PickCycleAttack`; then the repeat attack (T), then a headless `enemy_attack` |

- One random stream (seeded by `--seed` in headless runs) serves the strafe side and the run-in pick, in the order the
  states ask, so a seeded run picks the same sides and attacks as before.
- `Tuning` is the actor file's `controller` section (attack range, cooldown, run-in distance); the F1 Enemy panel's
  Next attack picks `forcedAttack` (a test tool).

## Reactions (the actor file's `reactions` section)

`HitReaction::Push` turns the attacker → enemy direction toward the attack's side (left / right / straight, set per
attack) by `reactions.push.sideSwingDegrees`; that push is also the hit's `direction` (the Director's knockback). The
enemy keeps the last blow (push + the way it faced) and, when the damage signal says how it takes it (flinch, hurt,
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
  ActorBody *-- BodyReactionSet
```

```mermaid
sequenceDiagram
  participant E as ActorBody (enemy)
  participant S as BodyReactionSet
  participant B as BoneBend
  participant T as hurt / countered clip track
  E->>E: hit lambda: push (sideSwingDegrees), keep the blow
  E->>S: damage signal read: Start(blow, flinch / hurt / countered)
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
