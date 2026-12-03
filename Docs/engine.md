# Engine (`Engine/`)

The engine layer: it never includes game code (the pre-commit check refuses it). The game builds on these classes;
how the game uses them is on the other pages.

## Components

A `GameObject` owns its components (`AddComponent`); each one is updated with the object.

```mermaid
classDiagram
  class Component
  class GameObject
  GameObject *-- Component : owns
  namespace Components {
    class Transform
    class MeshRenderer
    class Animator
    class Skeleton
    class StateMachine
    class StateNode
    class CameraComponent
    class LightComponent
    class Collider
    class BaseCollider
    class CapsuleCollider
    class SphereCollider
    class ContactTracker
  }
  Component <|-- Transform
  Component <|-- MeshRenderer
  Component <|-- Animator
  Component <|-- Skeleton
  Component <|-- StateMachine
  Component <|-- CameraComponent
  Component <|-- LightComponent
  Component <|-- Collider
  Component <|-- BaseCollider
  BaseCollider <|-- CapsuleCollider
  BaseCollider <|-- SphereCollider
  StateMachine *-- StateNode : states
  BaseCollider *-- ContactTracker : enter / stay / exit
  Collider *-- ContactTracker
  Animator ..> AnimationData : plays clips
  Skeleton *-- BoneNode : bone tree
```

- `Skeleton` also keeps per-bone **offsets** applied after the animation (`SetBoneOffset`): the body reactions
  ([enemy.md](enemy.md)) and the enemy's neck twist write them.
- `StateMachine` / `StateNode` run the C++ Enemy's states; the actors' states are data ([actor.md](actor.md)).

## Timelines

```mermaid
classDiagram
  class Timeline
  class ITimelineTrack {
    <<interface>>
  }
  class BlendSpaceTrack
  Timeline o-- ITimelineTrack : tracks over a frame range
  ITimelineTrack <|.. BlendSpaceTrack
```

`BlendSpaceTrack` places looping clips round a circle by the direction they move in and blends by the stick. The
track kinds and the `.timeline` files are on [timeline.md](timeline.md).

## Core

```mermaid
classDiagram
  class IGame {
    <<interface>>
  }
  class IScene {
    <<interface>>
  }
  class BaseScene
  class SceneManager
  IScene <|.. BaseScene
  SceneManager --> IScene : runs the current one
  namespace Rendering {
    class Renderer
    class ShadowMap
    class PostProcess
    class Material
    class Texture
    class TextureCube
    class Skybox
    class ParticleSystem
    class VfxLibrary
    class HitboxDebugRenderer
    class GpuProfiler
  }
  Renderer *-- ShadowMap
  Renderer *-- PostProcess
  Skybox *-- TextureCube
  VfxLibrary --> ParticleSystem : spawns into
  namespace Services {
    class ResourceManager
    class InputManager
    class Gamepad
    class Sound
    class ImGuiLayer
    class Headless
    class Perlin1D
    class StaticCollisionMesh
    class Debug
  }
  InputManager --> Gamepad : Raw Input
```

| Class | What it is |
|---|---|
| `Renderer` | the scene pipeline: frame constants, shadow map, post-process, look profiles, in a fixed order per frame |
| `Material` / `Texture` / `TextureCube` | a shader pair + parameters; 2D and cube textures; `Skybox` draws first, not a GameObject |
| `ParticleSystem` / `VfxLibrary` | CPU particles in one draw call; the effect files (`Vfx/*.vfx.json`) that spawn into it |
| `HitboxDebugRenderer` / `GpuProfiler` | the collider wireframes; GPU time per pass |
| `ResourceManager` | the model / clip / material cache |
| `InputManager` / `Gamepad` | keys, mouse and the pad (Raw Input + HID) |
| `Sound` | the game's audio, a static class |
| `ImGuiLayer` | the debug panels and the HUD font |
| `Headless` | `--script --seed --log` runs (the golden test) |
| `Perlin1D` | 1D noise for camera shake |
| `StaticCollisionMesh` | the arena's triangles in a grid, swept by `StageMover` |
| `Debug` | the log |

## Platform

```mermaid
classDiagram
  class Window
  class GraphicDevice
  class IGame {
    <<interface>>
  }
  class Game
  class EditorGame
  IGame <|.. Game : BADASS.exe
  IGame <|.. EditorGame : BadassEditor.exe
  GraphicDevice ..> Window : swap chain, render targets
```

`Engine/Platform/Main.cpp`'s loop runs the `IGame` at a fixed 60 Hz (time is accumulated, at most 5 ticks per frame).
