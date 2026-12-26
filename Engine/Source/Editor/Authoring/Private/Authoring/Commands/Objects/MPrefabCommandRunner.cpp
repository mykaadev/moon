#include "Authoring/Commands/Objects/MPrefabCommandRunner.h"

#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"

void MPrefabCommandRunner::RegisterCommands(MCommandRegistry& Commands, const TSharedPtr<MPrefabCommandRunner>& Runner)
{
    const FAuthoringCommandContext& Context = Runner->Context;
    const FCommandInput Entity =
        FCommandInput::MakeRequired("entity", "entity", "The entity's name, or # and its number");

    FCommandDesc Create("prefab.create", "Make Prefab");
    Create.Category = "Prefab";
    Create.Description = "Makes a prefab from an entity and the entities under it, in Content/Prefabs; they become its "
        "first instance. Instances under it nest in the prefab, and an instance's root makes a variant of its prefab.";
    Create.Inputs = {
        Entity,
        FCommandInput::MakeOptional("name", "text", "The prefab's name; left out, the entity's"),
        FCommandInput::MakeOptional("folder", "folder in Content", "Left out, Prefabs"),
    };
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Create), Context,
        MCommandRegistry::Bind(Runner, &MPrefabCommandRunner::Create));

    FCommandDesc Place("prefab.place", "Place Prefab");
    Place.Category = "Prefab";
    Place.Description = "Places an instance of a prefab, or of a scene: its entities, which follow it, under a new "
        "root named after the scene.";
    Place.Inputs = {
        FCommandInput::MakeRequired("prefab", "asset",
            "A prefab or a scene: its name, its path in Content such as Prefabs/Rock, or its id"),
        FCommandInput::MakeOptional("location", "vector", ""),
        FCommandInput::MakeOptional("parent", "entity", ""),
    };
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Place), Context,
        MCommandRegistry::Bind(Runner, &MPrefabCommandRunner::Place));

    FCommandDesc Apply("prefab.apply", "Apply to Prefab");
    Apply.Category = "Prefab";
    Apply.Description = "Writes an instance's values, or one of its properties, into its prefab; every "
        "other instance follows them where it did not change a value itself. Undo takes back the instances and the "
        "prefab's files together.";
    Apply.Inputs = {
        Entity,
        FCommandInput::MakeOptional("path", "property path",
            "Such as Sprite.Tint; left out, every value of the instance"),
    };
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Apply), Context,
        MCommandRegistry::Bind(Runner, &MPrefabCommandRunner::Apply));

    FCommandDesc Revert("prefab.revert", "Revert to Prefab");
    Revert.Category = "Prefab";
    Revert.Description = "Takes an entity of an instance back to its prefab's values: every value but a root's place, "
        "or one property.";
    Revert.Inputs = {
        Entity,
        FCommandInput::MakeOptional("path", "property path", "Such as Sprite.Tint; left out, every value"),
    };
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Revert), Context,
        MCommandRegistry::Bind(Runner, &MPrefabCommandRunner::Revert));

    FCommandDesc Unpack("prefab.unpack", "Unpack Prefab Instance");
    Unpack.Category = "Prefab";
    Unpack.Description = "Its entities stop following the prefab.";
    Unpack.Inputs = {Entity};
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Unpack), Context,
        MCommandRegistry::Bind(Runner, &MPrefabCommandRunner::Unpack));
}
