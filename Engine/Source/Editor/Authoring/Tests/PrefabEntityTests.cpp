#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MAuthoringTestProject.h"

// The prefab Rock open in a document of its own beside the scene, as in the editor's tab
struct FRockTab final
{
    /** Constructor */
    explicit FRockTab(MAuthoringTestProject& InProject)
        : Project(InProject), History(*World, InProject.Types), Document(History, InProject.Types, InProject.Content, InProject.Library)
    {
        REQUIRE(Document.Open(Project.GetPrefabFile("Rock")).IsOk());
        Project.Other = &Document;
    }

    /** Saves both documents */
    void Save() { REQUIRE(Project.Run("file.saveAll").IsOk()); }

    /** The root of the prefab */
    [[nodiscard]] FEntity GetRoot() const { return World->FindEntity("Rock"); }

    /** The project */
    MAuthoringTestProject& Project;

    /** The prefab's world */
    TUniquePtr<MWorld> World = MWorld::Create();

    /** Its history */
    MTransactions History;

    /** Its document */
    MSceneDocument Document;
};

TEST_CASE("Open instances get the entities that a saved prefab gains, under their parents there and with their references")
{
    MAuthoringTestProject Project;
    const FEntityId RootId = Project.Place("Rock").GetId();
    const FEntityId SecondId = Project.Place("Rock").GetId();
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    FRockTab Tab(Project);

    // A child of a child, whose id may come before or after its parent's
    const FEntity Moss = MAuthoringTestProject::AddSprite(*Tab.World, "Moss", MAuthoringTestProject::Red);
    const FEntity Beetle = MAuthoringTestProject::AddSprite(*Tab.World, "Beetle", MAuthoringTestProject::Gray);
    REQUIRE(Moss.SetParent(Tab.GetRoot()));
    REQUIRE(Beetle.SetParent(Moss));
    Tab.Save();
    for (const FEntityId Id : {RootId, SecondId})
    {
        const FEntity NewMoss = Project.FindMember(Id, Moss.GetId().ToString());
        const FEntity NewBeetle = Project.FindMember(Id, Beetle.GetId().ToString());
        REQUIRE(NewMoss.IsValid());
        REQUIRE(NewBeetle.IsValid());
        CHECK(NewMoss.GetName() == "Moss");
        CHECK(NewMoss.GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Red);
        CHECK(NewMoss.GetParent() == Project.World->FindById(Id));
        CHECK(NewBeetle.GetParent() == NewMoss);
        CHECK(SPrefabLibrarySubsystem::GetInstanceEntities(Project.World->FindById(Id)).Num() == 4);
    }
    CHECK(Project.Document->GetUnsavedCount() == 0);

    // The two change places in the prefab
    REQUIRE(Beetle.SetParent(Tab.GetRoot()));
    REQUIRE(Moss.SetParent(Beetle));
    Tab.Save();
    CHECK(Project.FindMember(RootId, Beetle.GetId().ToString()).GetParent() == Project.World->FindById(RootId));
    CHECK(Project.FindMember(RootId, Moss.GetId().ToString()).GetParent() == Project.FindMember(RootId, Beetle.GetId().ToString()));
    CHECK(Project.Document->GetUnsavedCount() == 0);
}

TEST_CASE("Open instances lose the entities that a saved prefab loses, and what the scene put under one stays in its place")
{
    MAuthoringTestProject Project;
    const FEntity Root = Project.Place("Rock");
    const FEntity Crystal = SPrefabLibrarySubsystem::GetInstanceEntities(Root)[1];
    const FString CrystalPath = Crystal.GetComponent<CPrefabLinkComponent>().Path;
    Root.EditComponent<CTransformComponent>().Local.Location = FVector(100.0f, 0.0f, 0.0f);
    Crystal.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 10.0f, 0.0f);
    const FEntity Lamp = MAuthoringTestProject::AddSprite(*Project.World, "Lamp", MAuthoringTestProject::Red);
    REQUIRE(Lamp.SetParent(Crystal));
    Lamp.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 1.0f);
    const FEntity Bulb = MAuthoringTestProject::AddSprite(*Project.World, "Bulb", MAuthoringTestProject::Red);
    REQUIRE(Bulb.SetParent(Lamp));
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    FRockTab Tab(Project);
    const FEntityId CrystalId = Tab.World->FindEntity("Crystal").GetId();
    const FString CrystalText = MAuthoringTestProject::ReadObject(Tab.Document.GetSceneFile(), CrystalId);
    Tab.World->FindEntity("Crystal").Destroy();
    Tab.Save();
    CHECK_FALSE(Project.FindMember(Root.GetId(), CrystalPath).IsValid());
    REQUIRE(Lamp.IsValid());
    CHECK(Lamp.GetParent() == Root);
    CHECK(Lamp.ComputeWorldTransform().Location == FVector(100.0f, 10.0f, 1.0f));
    REQUIRE(Bulb.IsValid());
    CHECK(Bulb.GetParent() == Lamp);

    // The file keeps what the instance changed on the crystal, which has it again when the prefab does
    Tab.Save();
    CHECK(Project.ReadObject(Root.GetId()).Contains(FString::Format("[Overrides.{}.Components.Transform]", CrystalPath)));
    MAuthoringTestProject::WriteObject(Tab.Document.GetSceneFile(), CrystalId, CrystalText);
    REQUIRE(Tab.Document.Open(Tab.Document.GetSceneFile()).IsOk());
    Tab.GetRoot().EditComponent<CSpriteComponent>().Size = FVector2(3.0f, 3.0f);
    Tab.Save();
    const FEntity Back = Project.FindMember(Root.GetId(), CrystalPath);
    REQUIRE(Back.IsValid());
    CHECK(Back.GetParent() == Root);
    CHECK(Back.GetComponent<CTransformComponent>().Local.Location == FVector(0.0f, 10.0f, 0.0f));
    CHECK(Project.Document->GetUnsavedCount() == 0);
}
