#include "Commands/MPrefabCommandRunner.h"

void MPrefabCommandRunner::RegisterCommands(MCommands& Commands, const TSharedPtr<MPrefabCommandRunner>& Runner)
{
    const TFunction<bool()>& CanEdit = Runner->Context.CanEdit;
    const FCommandInput Entity{
        .Name = "entity", .Type = "entity", .bRequired = true, .Description = "The entity's name, or # and its number"};
    Commands.Register({.Id = "prefab.create",
        .Title = "Make Prefab",
        .Category = "Prefab",
        .Description = "Makes a prefab from an entity and the entities under it, in Content/Prefabs; they become its "
                       "first instance. Instances under it nest in the prefab, and an instance's root makes a variant "
                       "of its prefab.",
        .Inputs = {Entity,
            {.Name = "name", .Type = "text", .Description = "The prefab's name; left out, the entity's"},
            {.Name = "folder", .Type = "folder in Content", .Description = "Left out, Prefabs"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Create)});
    Commands.Register({.Id = "prefab.place",
        .Title = "Place Prefab",
        .Category = "Prefab",
        .Description = "Places an instance of a prefab, or of a scene: its entities, which follow it, under a new root "
                       "named after the scene.",
        .Inputs = {{.Name = "prefab",
                       .Type = "asset",
                       .bRequired = true,
                       .Description = "A prefab or a scene: its name, its path in Content such as Prefabs/Rock, or "
                                      "its id"},
            {.Name = "location", .Type = "vector"},
            {.Name = "parent", .Type = "entity"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Place)});
    Commands.Register({.Id = "prefab.apply",
        .Title = "Apply Overrides to Prefab",
        .Category = "Prefab",
        .Description = "Writes an instance's values into its prefab, or one property of an entity with --path; every "
                       "other instance follows them where it did not change a value itself. Undo takes back the "
                       "instances and the prefab's files together.",
        .Inputs = {Entity,
            {.Name = "path",
                .Type = "property path",
                .Description = "Such as Sprite.Tint; left out, every value of the instance"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Apply)});
    Commands.Register({.Id = "prefab.revert",
        .Title = "Revert to Prefab",
        .Category = "Prefab",
        .Description = "Takes an entity of an instance back to its prefab's values: every value but a root's place, "
                       "or one property with --path.",
        .Inputs = {Entity,
            {.Name = "path", .Type = "property path", .Description = "Such as Sprite.Tint; left out, every value"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Revert)});
    Commands.Register({.Id = "prefab.unpack",
        .Title = "Unpack",
        .Category = "Prefab",
        .Description = "Makes an instance's entities plain entities, which no longer follow the prefab; the instances "
                       "it held stay instances.",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Unpack)});
}
