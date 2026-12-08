# Actor runtime

An actor is one `Game/Assets/Actors/<id>.actor.json` file. The player runs fully on it. The enemy's body is still the
an `ActorBody` too, with the parts its file switches on, and its states are pressed by its AI controller (see [enemy.md](enemy.md)).

## Loading

`ActorSpawner` reads every actor file, checks it the same way the title screen does, and builds what passes.
A refused file is listed on the title screen with every problem (`TitleScene`, `ActorSpawner::RefusedFiles`).

```mermaid
flowchart LR
  File["*.actor.json"] --> Loader["ActorFile<br/>strict load, one refusal per file"]
  Loader --> Runtime["Actor<br/>brain side: rows, states, numbers"]
  Loader --> Body["ActorBody<br/>body side: model, colliders, clips"]
  Body --> Tasks["each state's Task binds to the body"]
  Cast["ActorSpawner"] --> Loader
  Cast --> Scene["DemoScene owns them"]
```

## Classes

```mermaid
classDiagram
  class Actor {
    -m_id, m_name, m_file
    -m_stats, m_effects, m_signals, m_input, m_modes
    -m_behaviorDef, m_behavior, m_signalDecls, m_effectDefs
    -m_hitRules, m_staggerConditions, m_damageReactions, m_counterBoxConditions
    -m_body, m_directorInbox, m_hooks, m_controller
    -m_phase, m_phaseCount
    +GetId() GetName() GetFile()
    +GetStats() GetInput() GetEffects() const GetModes() const ChooseMode(mode, option)
    +GetSignals() OpenSignals() Post(signal) PostToDirector(signal) FindSignalDecl(id) MakeSignal(decl, payload)
    +GetCurrentState() GetPreviousState() CurrentParamOn(id) RowsHold(rows)
    +StartBehavior() BindTasks(problems) TraceBehavior(sink)
    +ClassifyHit(IncomingHit) HitClass
    +IsDead() GetPhasesLeft() AtPhaseLine() StartNextPhase()
    +HasCounterBoxRule() CounterBoxOn() GetDamageReactionRules()
    +GetBody() AttachBody(body, hooks) DetachBody() SetController(f) SetDirectorInbox(inbox)
    +Tick(input, frozen, steps, dt)
  }
  class HitClass {
    hitType
    staggerable
  }
  class IncomingHit {
    counterMove
  }
  class DamageReaction {
    event, when
    reaction, counterFreeze
    post, replay, replayConditions
  }
  class Behavior {
    selects one state per tick
    runs its Task
    ParamTable instance
  }
  class BehaviorDef {
    isReadInput
    vector~LayerDef~ layers
  }
  class LayerDef {
    states (file order = priority)
    initial, fallback
  }
  class StateDef {
    id, name, parent, group
    taskId, Task task
    params
    require, leaveConditions, exit
    forced, restartable, final
    onEnter, reactions
  }
  class Task {
    <<interface>>
    Configure(tuning, schema)
    Bind(actor)
    Enter(ctx) Update(ctx) Exit(ctx)
    Done()
  }
  class TaskRegistry {
    Register(id, factory)
    Create(id)
    Ids()
  }
  class ActorBody {
    GameObject + IHitReceiver + IAttacker + MotionOwner
    colliders, clips, timelines
  }
  Actor *-- Behavior
  Actor *-- BehaviorDef
  BehaviorDef *-- LayerDef
  LayerDef *-- StateDef
  StateDef o-- Task
  TaskRegistry ..> Task : creates by id
  Actor --> ActorBody : body
  Actor *-- ActorStats
  Actor *-- EffectSet
  Actor *-- SignalBoard
  Actor *-- InputActionSet
  Actor ..> HitClass : ClassifyHit returns
  Actor ..> IncomingHit : the hit rows see it during ClassifyHit
```

- **Require tags** (`RequireTag`: input, stat, effect, signal, current param, mode, hit) are the only conditions. A
  `hit` row (`{ "hit": "counterMove" }`) is read only by `hitRules` and `staggerConditions`, where the hit reaching the body is in
  view (`IncomingHit`); anywhere else the loader refuses it. A state enters when
  all its `require` rows hold and the current state may be left (`leaveConditions`, or `forced` for Hurt and Dead).
- **Tasks** are the C++ part a state runs (`Game/Actor/Tasks/*Task.cpp`). One file per Task plus one line in
  `TaskList.cpp`. A state whose Task isn't written yet is a TODO: the selector logs "would enter" and skips it.
- **Params** are per-state instance data (`ParamTable`), copied on enter and dropped on exit. Timeline param bars
  write them (`cancelWindow`, `armor`).
- **Stats** (`ActorStats`) are the character's numbers (hp, rage, moveSpeed, damageDealt); **effects** stack
  modifiers on them for a time (Adrenaline Rush, Rage Mode). Only the Status resolver writes stats.

### Stats

```mermaid
classDiagram
  class ActorStats {
    Declare(decl) at load
    GetValue(id) / ValueOr(id, fallback)
    Value(slot), Base(slot), Min, Max
    SetValue(key, id, value) / SetBase(key, slot, value)
    GetStats() every descriptor
  }
  class StatDecl {
    id, name, unit
    min, max, default
  }
  class StatWriteKey {
    only StatusResolver can make one
  }
  class EffectSet {
    Modify(statId, value)
  }
  ActorStats *-- StatDecl
  ActorStats ..> EffectSet : a read asks the effects
  ActorStats ..> StatWriteKey : every write needs one
```

- One descriptor per number, in the actor file's `stats` list: `{ "id", "name", "unit", "min", "max", "default" }`.
  Rows (`{ "stat": "hp", ... }`) and effect changes (`{ "stat": "moveSpeed", ... }`) name a stat by its id.
- Files written before the rename (`attributes`, `base`, `attribute`) still load in the game; the editor upgrades
  them to the new keys when it opens them (`ActorFormat::UpgradeKeys`), so the next save writes the new keys.
- The editor's Actor tab shows every stat on one card (name, start value, unit, range).
- **Signals** have a lifetime and a clock; actors post to the Director's inbox and read damage signals next tick.
- **Hierarchy:** `StateDef` has `parent` and `group`, and the file format has `layers[]`, but the runtime runs
  `layers[0]` only and the player's states are one flat list. The layered HFSM is designed, not built.

## The player's states (`player.actor.json`)

```mermaid
stateDiagram-v2
  [*] --> neutral
  neutral --> moving : move held
  moving --> neutral : released
  neutral --> attacking : attack
  neutral --> heavyAttacking : heavy
  neutral --> dodging : dodge
  neutral --> countering : counter
  neutral --> fury : attack with 3 Rush stacks
  neutral --> rageActivating : rage, meter full
  attacking --> neutral : Task done
  dodging --> neutral : Task done
  countering --> neutral : Task done
  hurt --> neutral : Task done
  dead --> [*]
  note right of neutral
    Any state can switch when the current one may be left
    (its cancelWindow param is on). hurt and dead are forced:
    they enter from anywhere. File order decides ties.
  end note
```

| State | Task | Enters when |
|---|---|---|
| dead | Death | hp ≤ 0 (forced, final) |
| hurt | Hurt | signal Damaged (forced) |
| countering | Counter | counter pressed |
| rageActivating | Pose | rage pressed, rage ≥ max, no Rage Mode |
| fury | FuryStrike | attack pressed with 3 Adrenaline Rush stacks |
| attacking | Strike | attack pressed (combo jab → cross → hook, leap when far) |
| heavyAttacking | Strike | heavy pressed |
| dodging | Dodge | dodge pressed (Rush reactions on PerfectDodged) |
| moving | Locomotion | move held |
| neutral | Idle | otherwise |

## Body helpers

```mermaid
classDiagram
  class Component
  class ActorBody
  class BodyMotor
  class MotionMemory
  class MotionTurner {
    <<interface>>
  }
  Component <|-- BodyMotor
  ActorBody *-- BodyMotor : GetMotor()
  ActorBody *-- MotionMemory : one state per motion key
  MotionTurner <|.. ActorBody : with a tracking section: its own turn, wind-up twist, neck
```

- `BodyMotor`: what a body can do in any state: read the stick on screen, hold a lock-on target, move and turn. Tasks call it; while its actor decides it holds the move (`BeginDecide` … `ApplyDecided`, RF-12).
- `MotionMemory`: the state of every registered motion of one body (ids that share a key share a state).
- `MotionTurner`: how a body turns for a motion; only a body with those numbers offers it (today the enemy).
