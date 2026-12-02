# 2D Physics

**Status:** built, roadmap step 4. The [2D Physics reference](../../Reference/Physics2D.md) describes the result; this page keeps the decisions.

The roadmap asks Moon Miner to use every engine feature, physics included. The [Engine Guide](../EngineGuide.md#physics) already chose Box2D for 2D: one library, used privately, with components that hold settings and never library pointers.

## Decisions

| Question | Decision | Why |
| --- | --- | --- |
| Where do the components live? | `FBody2DComponent` and `FCollider2DComponent` are in the **World** module, registered with the engine's other components; the simulation is the **Physics2D** module | components are data: the editor, the command-line tool, scenes and prefabs read and save them without linking the physics library |
| What is the truth: the transform or the body? | the **transform**, as for every entity. The physics takes what gameplay changed before each step and writes the result after it | gameplay, the editor and saved scenes all place entities through transforms; a second place to put an entity would make two answers to "where is it" |
| How does the physics know what gameplay changed? | it remembers what it last took or wrote for each body, and compares | no change flags to forget, and an untouched body costs nothing to pass on; a value that gameplay sets is never lost |
| When does it run? | a world subsystem in a new **`Physics` tick group**, between `PrePhysics` and `PostPhysics`, fixed steps only | the tick groups already named the place for it; gameplay steers before and reacts after, in the same step |
| How does gameplay hear about contacts? | the pairs that began in the last step, and what touches now, both kept by the subsystem until the next step | a list to read when it suits the rule, not callbacks in the middle of the solver, where changing the world would be unsafe |
| Which units? | centimeters and degrees outside, as everywhere in the engine; meters and radians only inside the module | the library is tuned for meters; one conversion at one boundary keeps everything else in the engine's units |
| Which plane? | the top-down plane, as the renderer draws today; shapes face the way their entity faces, as sprites do | a collider sized like its sprite lines up with it, whatever way the entity turns |
| Who adds the physics? | the application, to every game world and play world; tests add it themselves | a game gets physics by adding components, without setup code |
| Gravity? | in the scene's World Settings, zero by default | it belongs to the scene, and a top-down scene has none |

## Moon Miner on the physics

Moon Miner's ship, rocks and debris are bodies:

| Entity | Body | Collider | Rules |
| --- | --- | --- | --- |
| Ship | dynamic | circle, no friction, restitution 0.4 | its controls set its velocity and angular velocity; it bounces off the rocks and the walls with its old bounce factor |
| Rock | kinematic | circle, no friction | it drifts and spins at its velocities; its rules turn it back before the base and at the world's edge; the ship cannot push it |
| Debris | kinematic | circle sensor | it wraps around the world's edge; a hit comes from `IsTouching(Piece, Ship)` while the hit cooldown allows |
| Wall | none: a static body | box, just outside the world's edge | the ship bounces off; rocks and debris pass through walls, as kinematic bodies do |

The rules that steer run in `PrePhysics`, and those that read the result (hits, mining, oxygen) in `PostPhysics`. The step that copied 2D positions into transforms is gone: the physics writes the transforms. The recorded autopilot runs were recorded again: the physics solves the same bounces in its own way, so every run ends differently, while the game plays the same.

