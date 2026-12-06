# Badass Editor and the asset converter

The editor edits the files the game reads. It never changes the game in memory: a saved file is picked up by the
running game (a timeline at its next start, an actor file on Retry).

```mermaid
flowchart LR
  WS["ActorWorkspace<br/>the one selected actor"] --> AT["ActorTab<br/>body, colliders, stats, clips"]
  WS --> TT["TimelineTab<br/>clips + bars, preview, save"]
  WS --> BT["BehaviorTab<br/>(hidden for now)"]
  AT --> Files["*.actor.json"]
  TT --> TFiles["*.timeline"]
  AT -. "Import FBX" .-> FI["FbxImport"] -. runs .-> Conv["AssetConverter.exe"]
  Conv --> Anim["Animations/Imported/&lt;actor&gt;/*.anim"]
  AT --> MP["ModelPreview"]
  TT --> MP
```

| Class | Role |
|---|---|
| `EditorGame` (`Editor/EditorGame.cpp`) | the editor's `IGame`: tab bar, the hidden tabs (Behavior, Scenario, Playground) |
| `ActorWorkspace` / `ActorDocument` | every actor file, its unsaved edits, the shared selection |
| `ActorTab` | the actor's body, colliders, stats, clips, FBX import, its Settings card (the body's settings sections and every state's Task tuning) |
| `TimelineTab` | the actor's timelines: drag bars, add / delete, undo, save through the game's own check |
| `BehaviorTab` / `BehaviorDocument` | the actor's states and rows (built, hidden) |
| `ModelPreview` | draws the actor's model, a clip at a frame, its colliders |
| `EditorStyle` | the light-blue look |
| `FbxImport` | picks an FBX, runs the converter, names the clip |
| `JsonFields` (`Editor/JsonFields.h`) | a settings object's plain values as fields (numbers, true / false, text, short number lists, nested groups), committed when a field is let go: the Settings card and the Behavior tab's Task settings |

A collider is placed one of three ways, the same three the game reads (`ActorBody`): **on a bone** (`bone`,
`offset`, `halfHeight` for a capsule), **along a limb** (`limb`: from, joint, back, reach; always a capsule) or
**between two bones** (`between`: [bone, bone]; always a sphere, e.g. the enemy's slam). The collider window
shows only the fields of the current placement; switching keeps the bone it was on.

Saving: every save writes `<file>.tmp`, then replaces the file in one step, so the game never reads half a file.
A file the game would refuse is not written; the tab lists why.

`Tools/AssetConverter/main.cpp`: `--anim <in.fbx> <out.anim> [--in-place]` converts the first animation;
`--in-place <file.anim>` pins the hips' x / z (keeps the height) so the clip doesn't carry the body.

## The editor's entry point

```mermaid
classDiagram
  class IGame {
    <<interface>>
  }
  class EditorGame
  IGame <|.. EditorGame
  EditorGame *-- ActorWorkspace : the actor files
  EditorGame *-- ActorTab
  EditorGame *-- TimelineTab
  EditorGame *-- BehaviorTab
```

`EditorGame` is the editor's `IGame`: it loads the actor folder into one `ActorWorkspace` and switches its tabs.
