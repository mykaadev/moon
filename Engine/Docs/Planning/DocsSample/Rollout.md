# For the docs rollout

What changed during phases 2 to 4, to write once, in the sample's style, after step 20.

| Step | What to document |
| --- | --- |
| 2.2 | Details: a behavior's block has its on and off switch before its name; components come first, then behaviors in the order they run; **Add** has a Components and a Behaviors section |
| 2.3 | `OnValidate`: runs after an edit in Details, a property command, undo and redo, and reading a scene or prefab; add it to the World page's life table |
| 2.4 | Subsystem settings: a scene subsystem registers a settings struct with `RegisterSceneSettings`, edited in World Settings, read with `FScene::GetSettings<T>`; a session subsystem registers `TSetting`s, shown in Project Settings. Gravity moved to World Settings → Physics 2D |
| 2.5 | Behaviors read input: `GetWorld().GetSubsystem<MInput>()`, find actions in `OnSetup`, read them each step |
| 2.6 | Touch events: `GetEntity().FindOrAdd<FBody2DEvents>().OnTouchBegin.Add(this, &MShip::OnTouched)` in `OnSetup`; fired right after the physics step; bindings of removed behaviors go on their own; switched-off behaviors hear nothing; a destroyed entity gives no `OnTouchEnd` |
