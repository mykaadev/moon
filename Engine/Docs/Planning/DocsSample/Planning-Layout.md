# Planning layout (sample)

```
Engine/Docs/
├─ README.md          the index: one screen
├─ Guides/            about 10 short tasks, each 1–2 screens
├─ Reference/         one page per system, each 1–2 screens, with fresh screenshots
└─ Planning/          yours
   ├─ Roadmap.md      the phases: a table of features each, with checkmarks
   ├─ Backlog.md      one table: what, why it waits, what it needs
   ├─ Decisions.md    one table: date, choice, reason
   └─ UI/             the design boards, kept matching the built UI
```

**Deleted:**
- Research/: Tech Stack Evaluation and Feature Catalogue, 24,000 words.
- Stack Status: its open items move into the Roadmap's tables.
- Engine Guide: its principles go into the README, and its roadmap into Roadmap.md.
- Decisions/*: each page becomes a few rows in Decisions.md.
- A Trip to the Moon.

## Roadmap.md would read

✅ done · ⬜ to do · ➖ not needed

### Phase 2: Finish behaviors

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 2.1 | Behaviors on entities, with their life | reflection | ✅ | ✅ | ⬜ | ✅ | ⬜ |
| 2.2 | Behavior blocks in Details: Enabled in the header, components first, Behaviors in **Add** | 2.1 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| 2.3 | `OnValidate` | 2.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 2.4 | Subsystem settings | reflection | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 2.5 | Behaviors read input | input actions | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 2.6 | Events on components (touch, sensors), unbound automatically | 2D physics | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 2.7 | References to behaviors; two of one type on an entity | 2.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Phase 3: Moon Miner on behaviors

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 3.1 | The ship's controller | 2.5 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| 3.2 | Rocks, debris and base; Rock nests Crystal | 2.6 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| … | | | | | | | |

## Backlog.md would read

| Item | Why it waits | Needs |
| --- | --- | --- |
| Tilemaps and the tilemap editor | no game needs one yet | sprite sheets |
| Players rebinding controls | no menu for it yet | a user layer for input files |

## Decisions.md would read

| Date | Decision | Why |
| --- | --- | --- |
| 2026-12-02 | Behaviors are scripts on entities; the entity owns them, the world schedules them | gameplay shows and is edited on the entity it is about |
| 2026-12-02 | American spelling everywhere, `MBehavior` included | the coding standard |
| 2026-12-02 | Finish or remove a system before starting the next | no refactors under half-built systems |
| 2026-12-01 | Box2D for 2D physics, inside its own module | a hard problem, solved well, zlib license |
