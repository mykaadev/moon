# 15. Making a Scene

**Guide 15 of 18** · Previous: [14. Commands and Undo](14-CommandsAndUndo.md) · Next: [16. Making a Prefab](16-MakingAPrefab.md) · [All guides](../README.md#guides)

A scene is the world you build in the editor, saved as files: the game starts in it, and Play starts from it. In this guide you place a few entities, save them as a scene, look at the files, make the scene the one your game starts in, and point one entity at another.

You need: a project's editor, as in [guide 12](12-UsingTheEditor.md), with a texture or two in its `Content` folder. The examples use Moon Miner.

## Step 1: Build something

Open the editor: it opens the project's startup scene, which is Moon in Moon Miner. Choose **File → New Scene**: with nothing selected, Details says **Untitled scene**, a scene without a file yet, holding only its World Settings. Double-click **Base.png** in the Content Browser, then **Ore.png**, and move the ore to the right by dragging the second number of its **Location** in Details. Make a child of the base from the console (**`**):

```text
entity.create --name=Beacon --parent=Base --location=[0, 0, 0]
```

The **Save** button at the top right now says **Save 3**: three objects are not saved.

## Step 2: Save it

Press **Ctrl S**. A scene without a file asks for a name: type `Showcase` and press **Save**. The editor writes the scene in your project's `Content` folder:

```text
Content/Scenes/Showcase/Showcase.scene
Content/Scenes/Showcase/Objects/<one .toml file per entity>
```

Open one of the object files. It holds the entity's id, its name, its parent's id, and each component with only the values that are not the defaults, such as `Local.Location = [0.0, 300.0, 0.0]`. Move the ore again: **Save 1**, and Ctrl S writes that one file and nothing else.

## Step 3: Start the game in it

Choose **File → Set as Startup Scene**. The project file now names the scene:

```toml
StartupScene = "8437ba77-c160-4d0c-8ef2-f05b77a9d783"
```

Build and run the game: its log says `Loaded the scene Showcase (4 entities)`, the three you made and the World Settings, before the game's `OnStart` runs, so your code can find the scene's entities by name with `World.Find("Beacon")`. Press **Play** in the editor: the game runs with a copy of the scene as you are editing it, saved or not.

## Step 4: Point at another entity

A component or behaviour that refers to another entity holds an `FEntityRef`, which saves the entity's id and finds it again after loading. Add one to the drift behaviour of [guide 13](13-ReflectingComponents.md):

```cpp
class MDrift final : public MBehaviour
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        FTransformComponent& Transform = GetEntity().Get<FTransformComponent>();
        if (const MEntity Target = Toward.Resolve(GetWorld()); Target.IsValid())
        {
            // Head for the target at the velocity's speed
            const FVector Direction = (Target.Get<FTransformComponent>().Local.Location - Transform.Local.Location).GetSafeNormal();
            Transform.Local.Location += Direction * Velocity.Length() * FixedDeltaTime;
            return;
        }
        Transform.Local.Location += Velocity * FixedDeltaTime;
    }

    MPROPERTY(EditAnywhere)
    FVector Velocity{};

    /** The entity it drifts toward, when there is one */
    MPROPERTY(EditAnywhere)
    FEntityRef Toward;
};
```

`Toward.Resolve(GetWorld())` gives the entity, or an invalid handle when it is empty or the entity is gone. In Details, **Toward** shows a menu of the scene's entities. The type stays registered as in [guide 13](13-ReflectingComponents.md#step-2-register-the-type), so the editor and the startup scene know it before the game starts.

## Step 5: Keep your work

Change something and close the editor's window. It asks **Save changes before closing?**, lists the objects that would be lost, and offers **Save All**, **Don't Save** and **Cancel**. Opening another scene or starting a new one asks the same.

## Next

[16. Making a Prefab](16-MakingAPrefab.md) groups entities into a prefab and places it many times. [Scenes](../Reference/Scenes.md) describes the files and every call.
