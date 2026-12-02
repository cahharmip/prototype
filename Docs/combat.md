# Combat: from a hit to what the player sees

Three steps run once per tick, after every object has moved (see the frame in [architecture.md](architecture.md)).

```mermaid
flowchart LR
  C["Colliders<br/>this tick's contacts"] --> ER["EventResolver<br/>HitResult per hit"]
  ER --> SR["StatusResolver<br/>verdict: damage, stagger, Rage<br/>(the only writer of attributes)"]
  SR --> SD["ScenarioDirector<br/>first matching cue row → verbs"]
  SD --> R["Receivers<br/>camera · GameTime · ScreenFx · VFX · sound · HitMotion · aura"]
  SR -. "verdict events (Damaged, PerfectDodged …)" .-> Actors["actors' rows, next tick"]
```

## Hit types and priority

- `EventResolver` asks each victim to classify its own hit. The victim's `hitRules` (actor file) are checked top
  down and the first one that holds wins: armor → `Absorbed`, the dodge window → `PerfectDodge`. A counter move
  hitting an attacking enemy → `Counter`. Otherwise `Normal`.
- The hit types are the C++ enum `HitType` (`Engine/Component/HitData.h`): None, Normal, Absorbed, Counter,
  PerfectDodge. Their names are copied in 6 places today (D-135 wants them declared in a tool).

## StatusResolver (`Tuning/status.json`)

```mermaid
classDiagram
  class StatusResolver {
    Resolve(hits) StatusResult[]
    DrainMeters(bodies)
  }
  class StatusResult {
    attacker, victim, type
    damage, hpBefore, hpAfter
    died, staggerBroke
  }
  class AttackRow { tag, damage, stagger, breaksStagger }
  class HitTypeRow { damageScale, addsStagger }
  class RageRow { onLanding, onTaken, onParry, modeBreaksStagger }
  StatusResolver *-- AttackRow
  StatusResolver *-- HitTypeRow
  StatusResolver *-- RageRow
  StatusResolver ..> StatusResult : makes
```

An attack row is picked by the attacker's attack tag (`player.strike`, `player.fury`, `*`); its damage is scaled
by the hit type row; Rage gains come from the rage rows. Verdict events go to both sides' event boards.

## ScenarioDirector (`Tuning/director.json`)

A cue row = `when` (a hit type and attack tag, or an event with a name/value) + `do` (verbs in order). The first
matching row decides; rows marked `also` play on top and never decide. Row order is the priority.

| Verb group | Verbs | Receiver |
|---|---|---|
| time | `time.HitStop`, `time.WorldSlow`, `time.WorldNormal` | TimelinePlaylist freeze, `GameTime` |
| sequence | `sequence.Counter`, `sequence.PerfectDodge` | the Director's own slow-mo runs |
| camera | `camera.Shake`, `camera.Kick`, `camera.KickSideways`, `camera.Frame`, `camera.Release` | `MainCamera` |
| motion | `motion.Pushback` | `HitMotion` on the victim |
| look | `sparks.Burst`, `sparks.KneePressure`, `vfx.PlayHit`, `vfx.PlaySplash`, `vfx.PlayAtEvent`, `vfx.PlayAtSource`, `aura.Follow`, `screenFx.Play`, `screenFx.PlayHurtFlash`, `screenFx.Stop` | `HitSparks`, `VfxLibrary`, `BodyAura`, `ScreenFx` |
| sound | `sound.Play` | `Sound` |
| fury | `target.HoldForFury`, `target.ReleaseFuryHold` | the enemy |

## Game time (`Engine/Core/GameTime.h`)

One time curve for the world plus a per-actor channel table: an actor on the table runs at 1× while the world
follows the curve. Fury uses it (`time.WorldSlow 0.25`: the world slows, the player doesn't). Every object updates
inside a `GameTime::Scope` so its timelines read their own channel.
