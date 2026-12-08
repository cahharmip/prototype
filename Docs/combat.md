# Combat: from a hit to what the player sees

Three steps run once per tick, after every object has moved (see the frame in [architecture.md](architecture.md)).

```mermaid
flowchart LR
  C["Colliders<br/>this tick's contacts"] --> ER["EventResolver<br/>HitResult per hit"]
  ER --> SR["StatusResolver<br/>damage events: damage, stagger, Rage<br/>(the only writer of stats)"]
  SR --> SD["ScenarioDirector<br/>first matching cue row → actions"]
  SD --> R["Receivers<br/>camera · GameTime · ScreenFx · VFX · sound · HitMotion · aura"]
  SR -. "damage signals (Damaged, PerfectDodged …)" .-> Actors["actors' rows, next tick"]
  SR -->|"StatChanged (every value it writes)"| Bus["EventBus"]
  Bus --> HUD["HudGauges<br/>one GaugeView per hud.json gauge"]
```

## Hit types and priority

- `EventResolver` asks each victim to classify its own hit, the same call for every actor (`Actor::ClassifyHit`,
  RF-4c-3). The victim's `hitRules` (actor file) are checked top down and the first one that holds wins: the player's
  armor → `Absorbed`, its dodge window → `PerfectDodge`; the enemy's `{ "hit": "counterMove" }` + its `attacking`
  param → `Counter`. Otherwise `Normal`. The victim's `staggerConditions` rows say whether the hit adds stagger (the enemy:
  its `hurtable` param, false while Hurt or Countered; no list = always).
- The hit types are the C++ enum `HitType` (`Engine/Component/HitData.h`): None, Normal, Absorbed, Counter,
  PerfectDodge. Their names are copied in 6 places today (D-135 wants them declared in a tool).

## StatusResolver (`Tuning/status.json`)

```mermaid
classDiagram
  class StatusResolver {
    Resolve(hits) DamageEvent[]
    DecayMeters(actors)
  }
  class DamageEvent {
    attacker, victim, type
    damage, hpBefore, hpAfter
    died, phaseEnded, staggerBroke
  }
  class AttackRow { tag, damage, stagger, breaksStagger }
  class HitTypeRow { damageScale, addsStagger }
  class RageRow { onLanding, onTaken, onParry, modeBreaksStagger }
  StatusResolver *-- AttackRow
  StatusResolver *-- HitTypeRow
  StatusResolver *-- RageRow
  StatusResolver ..> DamageEvent : makes
```

An attack row is picked by the attacker's attack tag (`player.strike`, `player.fury`, `*`); its damage is scaled
by the hit type row; Rage gains come from the rage rows. Damage signals go to both sides' signal boards.

## Event bus and HUD gauges (`Tuning/hud.json`)

Whoever knows something happened publishes it once; whoever cares subscribes. The StatusResolver is the only writer
of stats, so it is the one publisher of `StatChanged`: each write that changes a value publishes
`{ actor, stat, value, max }` (`Write`, the one place it calls `SetBase`). The publisher never knows who listens.

```mermaid
classDiagram
  class IEventListener {
    <<interface>>
    OnEvent(event)
  }
  class EventBus {
    Subscribe(eventId, listener) Subscription
    Publish(event)
  }
  class ListenerRegistry {
    entries: token, eventId, listener
  }
  class Subscription {
    Cancel()
    unsubscribes when destroyed
  }
  class BusEvent {
    id
    data: StatChanged
  }
  class StatChanged {
    actor, stat, value, max
  }
  class GaugeView {
    decl, actor, value, max
    OnEvent(event)
    GetRatio()
  }
  class HudGauges {
    Load(hud.json)
    Build(bus, findActor)
    Draw(...)
  }
  class HudLayout {
    frame size, colour
    GaugeDecl list
    read by DataFile: sections frame, gauges
  }
  IEventListener <|.. GaugeView
  EventBus *-- ListenerRegistry : shared
  Subscription ..> ListenerRegistry : weak
  EventBus ..> BusEvent : carries
  BusEvent *-- StatChanged
  GaugeView *-- Subscription
  HudGauges *-- HudLayout
  HudGauges *-- GaugeView
```

```mermaid
sequenceDiagram
  participant DS as DemoScene.Init
  participant HG as HudGauges
  participant G as GaugeView (enemy hp)
  participant SR as StatusResolver
  participant Bus as EventBus
  DS->>HG: Build(bus, actor id → body)
  HG->>G: made with the stat's value + max read once, subscribes to StatChanged
  SR->>Bus: Publish StatChanged {enemy, hp, 62, 80}
  Bus->>G: OnEvent: its actor and stat → keep 62 / 80
  DS->>HG: DrawHud → Draw: each view's ratio, placed by hud.json
  Note over DS,G: Dispose clears the views, and each Subscription unsubscribes itself
```

- Listeners are called in subscribe order (deterministic runs). A listener may unsubscribe while it is called:
  `Publish` walks the tokens it took before the first call and skips the ones gone.
- The bus owns its `ListenerRegistry` through a `shared_ptr`; a `Subscription` holds a `weak_ptr`, so whichever is
  destroyed first, nothing dangles.
- A gauge's look is `bar` (left / top / width as a share of the screen plus pixels, height, colour) or `rage` (the
  rage gauge's own look from `rage_gauge.json`, under a `bar` gauge). A new bar (stagger, a second enemy) is one
  more entry in `hud.json`.
- The scene still decides when the HUD shows (not on the black screens) and maps an actor id to its body
  (`FindActorBody`: the enemy's actor is kept apart from the others until RF-4c-8b).
- Still read directly, not through the bus: whether the rage mode is on (the rage look's mode colour reads the
  actor's effects). An effect that modifies a shown stat would also not publish; none does today.

## ScenarioDirector (`Tuning/director.json`)

A cue row = `when` (a hit type and attack tag, or an inbox signal with a name/value) + `do` (actions in order). The first
matching row decides; rows marked `also` play on top and never decide. Row order is the priority.

| Action group | Actions | Receiver |
|---|---|---|
| time | `time.HitStop`, `time.WorldSlow`, `time.WorldNormal` | TimelinePlaylist freeze, `GameTime` |
| sequence | `sequence.Counter`, `sequence.PerfectDodge` | the Director's own slow-mo runs |
| camera | `camera.Shake` (seconds, amplitude, sustain, rampIn), `camera.Kick`, `camera.KickSideways`, `camera.Frame`, `camera.Release` | `MainCamera` |
| cutscene | `cutscene.Play` (a `.cutscene` by name; the `phase_line` row plays `phase2`) | `CutscenePlayer` ([cutscene.md](cutscene.md)) |
| motion | `motion.Pushback` | `HitMotion` on the victim |
| look | `sparks.Burst`, `sparks.KneePressure`, `sparks.SlamRing` (the source body's groundSlam ring), `vfx.PlayHit`, `vfx.PlaySplash`, `vfx.PlayAtEvent`, `vfx.PlayAtSource`, `aura.Follow`, `screenFx.Play`, `screenFx.PlayHurtFlash`, `screenFx.Stop` | `HitSparks`, `VfxLibrary`, `BodyAura`, `ScreenFx` |
| sound | `sound.Play` | `Sound` |
| fury | `target.FreezeForFury`, `target.EndFuryFreeze` | the enemy |

One tick of the Director is two steps in `DemoScene::ResolveHits` / `UpdateDirector` (S-13):

```mermaid
sequenceDiagram
  participant S as DemoScene
  participant D as ScenarioDirector
  S->>D: Resolve(hits, damageEvents)
  D->>D: PlayHitCues: each hit, first matching row decides
  D->>D: PlaySignalCues: each inbox signal, first matching row decides
  S->>D: Update(realDeltaTime)
  D->>D: UpdateCounter, UpdateDodge, UpdateWorldSlow (each asks for a time scale)
```

## Game time (`Engine/Core/GameTime.h`)

One time curve for the world plus a per-actor channel table: an actor on the table runs at 1× while the world
follows the curve. Fury uses it (`time.WorldSlow 0.25`: the world slows, the player doesn't). Every object updates
inside a `GameTime::Scope` so its timelines read their own channel.

## Receivers and helpers around the fight

```mermaid
classDiagram
  class DemoScene
  class LookDevScene
  class ScenarioDirector
  class HitSparks
  class BodyAura
  class RageGauge
  DemoScene <|-- LookDevScene : arena + fighters, the enemy idle
  ScenarioDirector *-- HitSparks : sparks.* actions
  class DirectorAction {
    name : "time.HitStop" …
    numbers, texts
  }
  ScenarioDirector *-- DirectorAction : each cue row's do, in order
  DemoScene *-- BodyAura : aura.Follow
  DemoScene *-- RageGauge : the rage bar's look
```

- `HitSparks`: the receiver of the Director's spark actions; the recipe of how sparks fly lives here.
- `BodyAura`: one shared effect that clings to a body (Rush stacks, Rage Mode), told by `aura.Follow`.
- `RageGauge`: the rage bar's look (fill, full pulse, mode colour), drawn under the player's HP gauge.
- `LookDevScene`: the look-dev / effects test scene (F2): the fight's arena and fighters, nothing ends the run.
