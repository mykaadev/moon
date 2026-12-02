# Planning layout (sample)

```
Engine/Docs/
├─ README.md          the index: one screen
├─ Guides/            about 10 short tasks, each 1–2 screens
├─ Reference/         one page per system, each 1–2 screens
└─ Planning/          yours
   ├─ Roadmap.md      the phases and steps, a box each
   ├─ Backlog.md      one line per item: what, and why it waits
   ├─ Decisions.md    one line per decision: date, choice, reason
   └─ UI/             the design boards, as they are
```

**Deleted:**
- Research/: Tech Stack Evaluation and Feature Catalogue, 24,000 words.
- Stack Status: its open items move into the Roadmap.
- Engine Guide: its principles go into the README, and its roadmap into Roadmap.md.
- Decisions/*: each page becomes a few lines in Decisions.md.
- A Trip to the Moon.

## Roadmap.md would read

**Phase 2: Finish behaviors**
- [ ] Behaviors in Details: the Enabled switch in the header, components then behaviors, Behaviors in **Add**
- [ ] `OnValidate`; subsystem settings in Project and World Settings
- [ ] Behaviors read input
- [ ] Events on components (touch, sensors), unbound automatically
- [ ] References to behaviors; two behaviors of one type on an entity

**Phase 3: Moon Miner on behaviors**
- [ ] …

## Decisions.md would read

| Date | Decision | Why |
| --- | --- | --- |
| 2026-12-02 | Behaviors are scripts on entities; the entity owns them, the world schedules them | gameplay shows and is edited on the entity it is about |
| 2026-12-02 | American spelling everywhere, `MBehavior` included | the coding standard |
| 2026-12-02 | Finish or remove a system before starting the next | no refactors under half-built systems |
| 2026-12-01 | Box2D for 2D physics, inside its own module | a hard problem, solved well, zlib license |
