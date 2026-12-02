# BADASS program document

The structure of the code lives here, as UML (Mermaid). Code comments are only for lines that are hard for a person
to read (D-153); what a part does, how the parts connect and why they are built that way is written here.

**Read it:** run `python Docs/view.py` and open `Docs/_view/index.html` (every diagram drawn, plus what changed in
the documents recently). GitHub shows the diagrams too; VS Code needs the "Markdown Preview Mermaid Support"
extension.

**Keep it true:** the pre-commit check refuses a commit that adds a code file this document doesn't name, and
lists any file or class the document names that no longer exists. A change to the structure updates these pages in
the same commit.

| Page | What it covers |
|---|---|
| [architecture.md](architecture.md) | projects and libraries, folders, one frame from input to draw |
| [actor.md](actor.md) | the actor runtime: files, body, behavior (states, Tasks), attributes, effects, events |
| [timeline.md](timeline.md) | `.timeline` files, the engine's tracks, registered motions |
| [combat.md](combat.md) | Event resolver → Status resolver → Scenario Director, hit types, verbs, game time |
| [enemy.md](enemy.md) | the enemy (still a C++ class): its states, attacks and reactions |
| [editor.md](editor.md) | the Badass Editor and the asset converter |
| [data_files.md](data_files.md) | every data file, who reads it, who writes it |
| [feature_map.md](feature_map.md) | a feature → the files that make it |
| [Skybox.md](Skybox.md), [FloorAndBlobShadow.md](FloorAndBlobShadow.md) | engine notes (rendering) |
