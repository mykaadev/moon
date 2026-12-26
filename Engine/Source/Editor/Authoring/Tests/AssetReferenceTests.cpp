#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LIdSearchLibrary.h"
#include "World/Components/CSpriteComponent.h"
#include "MAuthoringTestProject.h"

// Looks for the users of an asset, as a tool without an open scene does
class FReferenceTest final
{
public: // Functions
    /** What the commands of Project read, without the open scene */
    [[nodiscard]] static FAuthoringCommandContext MakeContext(const MAuthoringTestProject& Project)
    {
        FAuthoringCommandContext Context;
        Context.Assets = Project.Registry.Get();
        Context.Types = &Project.Types;
        return Context;
    }

    /** Writes Text as the asset Path in Content, of the type Type; its id */
    static FAssetId Write(MAuthoringTestProject& Project, FStringView Path, FStringView Type, FStringView Text)
    {
        const FAssetId Id = MAuthoringTestProject::WriteAsset(LPathLibrary::Combine(Project.Content, Path), Type, Text);
        Project.ReadContentAgain();
        return Id;
    }

    /** Adds an entity with a sprite of the picture Image to World, unsaved */
    static FEntity AddSprite(MWorld& World, FAssetId Image)
    {
        const FEntity Entity = World.CreateEntity("Unsaved sprite");
        Entity.SetId(FEntityId::New());
        Entity.AddComponent<CSpriteComponent>().Texture = Image;
        return Entity;
    }

    /** Adds Text as a new entity file of the scene Arena */
    static void WriteObject(const MAuthoringTestProject& Project, FStringView Text)
    {
        MAuthoringTestProject::WriteObject(LPathLibrary::Combine(Project.Content, "Arena.asset"), FEntityId::New(), Text);
    }
};

TEST_CASE("An id in a name or a note is text, and the same id in an asset field is a use")
{
    MAuthoringTestProject Project;
    const FAssetId Image = FReferenceTest::Write(Project, "Image.asset", "Texture", "image");
    const FAssetId Scene = FReferenceTest::Write(Project, "Arena.asset", "Scene", "[Scene]\nFormat = 1\n");
    const FAuthoringCommandContext Context = FReferenceTest::MakeContext(Project);
    const FString Text = FString::Format(
        "[Object]\nName = \"{}\"\nFolder = \"{}\"\n\n[Components.SceneSettings]\nNotes = \"{}\"\n", Image, Image, Image);
    FReferenceTest::WriteObject(Project, Text);
    CHECK(LAssetCommandsLibrary::FindUsers(Image, Context).IsEmpty());
    CHECK(LAssetCommandsLibrary::FindDependencies(Scene, Context).IsEmpty());
    CHECK(Project.Run("asset.delete Image").IsOk());
    REQUIRE(Project.Run("asset.undo").IsOk());

    FReferenceTest::WriteObject(Project, FString::Format("[Object]\nName = \"Crate\"\n\n[Components.Sprite]\nTexture = \"{}\"\n", Image));
    const FAssetUsers Users = LAssetCommandsLibrary::FindUsers(Image, Context);
    REQUIRE(Users.References.Num() == 1);
    CHECK(Users.Unread.IsEmpty());
    CHECK(Users.References[0].Where.Contains("Crate"));
    CHECK(Users.References[0].Field == "Sprite.Texture");
    CHECK(Users.References[0].Holder == Scene);
    CHECK(LAssetCommandsLibrary::FindDependencies(Scene, Context) == TArray<FAssetId>{Image});
    CHECK(Project.Run("asset.delete Image").IsError());
}

TEST_CASE("The prefab of an instance and what it changes inside are uses")
{
    const FGuid Prefab = FGuid::NewGuid();
    const FGuid Image = FGuid::NewGuid();
    const FString Text = FString::Format("[Object]\nName = \"Rock\"\nPrefab = \"{}\"\n\n[Overrides.abc]\nName = \"{}\"\n\n"
        "[Overrides.abc.Components.Sprite]\nTexture = \"{}\"\n", Prefab, Image, Image);
    const MComponentRegistry Types;
    const TResult<TArray<FFoundId>> Found = LIdSearchLibrary::FindInObject(Text, EPropertyType::AssetId, &Types);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 2);
    CHECK((*Found)[0].Field == "Prefab");
    CHECK((*Found)[0].Id == Prefab);
    CHECK((*Found)[1].Field == "Sprite.Texture");
    CHECK((*Found)[1].Id == Image);
    CHECK((*Found)[1].ObjectName == "Rock");
}

TEST_CASE("A component that no module here has still holds on to what it names, but not to an id inside a sentence")
{
    const FGuid Image = FGuid::NewGuid();
    const FString Text = FString::Format("[Object]\nName = \"Sky\"\n\n[Components.Unknown]\nPictures = [\"{}\"]\n"
        "Note = \"Looks like {}\"\n", Image, Image);
    const MComponentRegistry Types;
    const TResult<TArray<FFoundId>> Found = LIdSearchLibrary::FindInObject(Text, EPropertyType::AssetId, &Types);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);
    CHECK((*Found)[0].Field == "Unknown.Pictures");
}

TEST_CASE("A flipbook holds on to its sheet")
{
    MAuthoringTestProject Project;
    const FAssetId Sheet = FReferenceTest::Write(Project, "Sheet.asset", "Texture", "image");
    const FAssetId Walk = FReferenceTest::Write(
        Project, "Walk.asset", "Flipbook", FString::Format("[Flipbook]\nTexture = \"{}\"\n", Sheet));
    const FAssetUsers Users = LAssetCommandsLibrary::FindUsers(Sheet, FReferenceTest::MakeContext(Project));
    REQUIRE(Users.References.Num() == 1);
    CHECK(Users.References[0].Holder == Walk);
    CHECK(Users.References[0].Field == "Flipbook.Texture");
    CHECK(Project.Run("asset.delete Sheet").IsError());
}

TEST_CASE("A file that cannot be understood is told, hides no other user, and stops a delete")
{
    MAuthoringTestProject Project;
    const FAssetId Image = FReferenceTest::Write(Project, "Image.asset", "Texture", "image");
    const FAssetId Other = FReferenceTest::Write(Project, "Other.asset", "Texture", "image");
    (void)FReferenceTest::Write(Project, "Arena.asset", "Scene", "[Scene]\nFormat = 1\n");
    FReferenceTest::WriteObject(Project, FString::Format("[Object\nTexture = \"{}\"\n", Image));
    const FAuthoringCommandContext Context = FReferenceTest::MakeContext(Project);
    const FAssetUsers Only = LAssetCommandsLibrary::FindUsers(Image, Context);
    CHECK(Only.References.IsEmpty());
    REQUIRE(Only.Unread.Num() == 1);
    CHECK(Only.Unread[0].Where.Contains("Arena"));
    const TResult<FCommandResult> Refused = Project.Run("asset.delete Image");
    REQUIRE(Refused.IsError());
    CHECK(Refused.GetError().Message.Contains("1 file cannot be read and may use it too"));

    // The broken file does not name the other picture, so nothing keeps that one
    CHECK(LAssetCommandsLibrary::FindUsers(Other, Context).IsEmpty());
    FReferenceTest::WriteObject(Project, FString::Format("[Object]\nName = \"Crate\"\n\n[Components.Sprite]\nTexture = \"{}\"\n", Image));
    const FAssetUsers Both = LAssetCommandsLibrary::FindUsers(Image, Context);
    CHECK(Both.References.Num() == 1);
    CHECK(Both.Unread.Num() == 1);
    CHECK(Project.Run("asset.delete Image --force=no").IsError());
    REQUIRE(Project.Registry->FindAsset(Image) != nullptr);
    const TResult<FCommandResult> Forced = Project.Run("asset.delete Image --force");
    REQUIRE(Forced.IsOk());
    CHECK(Forced->Message.Contains("1 reference now points at nothing."));
    CHECK(Forced->Message.Contains("1 file could not be read"));
}

TEST_CASE("Unsaved changes in an open prefab count, and so does an untitled scene in another tab")
{
    MAuthoringTestProject Project;
    const FAssetId Image = FReferenceTest::Write(Project, "Image.asset", "Texture", "image");
    const TUniquePtr<MWorld> World = MWorld::Create();
    MTransactions Transactions(*World, Project.Types);
    MSceneDocument Document(Transactions, Project.Types, Project.Content, Project.Library);
    FAuthoringCommandContext Context = FReferenceTest::MakeContext(Project);
    Context.GetDocuments = [&Document]()
    {
        TArray<MSceneDocument*> Open;
        Open.Add(&Document);
        return Open;
    };
    REQUIRE(Document.Open(Project.GetPrefabFile("Rock")).IsOk());
    const FEntity Entity = FReferenceTest::AddSprite(*World, Image);
    CHECK(LAssetCommandsLibrary::FindUsers(Image, Context).References.Num() == 1);
    CHECK(LAssetCommandsLibrary::FindDependencies(Project.RockId, Context).Contains(Image));
    Entity.RemoveComponent<CSpriteComponent>();
    CHECK(LAssetCommandsLibrary::FindUsers(Image, Context).IsEmpty());

    Document.New();
    CHECK(LAssetCommandsLibrary::FindUsers(Image, Context).IsEmpty());
    (void)FReferenceTest::AddSprite(*World, Image);
    const FAssetUsers Users = LAssetCommandsLibrary::FindUsers(Image, Context);
    REQUIRE(Users.References.Num() == 1);
    CHECK(Users.References[0].Where.Contains("Untitled scene"));
    CHECK_FALSE(Users.References[0].Holder.IsValid());
}

TEST_CASE("The links are the same as a search for each asset finds, and one to a missing asset stays")
{
    MAuthoringTestProject Project;
    const FAssetId Sheet = FReferenceTest::Write(Project, "Sheet.asset", "Texture", "image");
    const FAssetId Walk = FReferenceTest::Write(
        Project, "Walk.asset", "Flipbook", FString::Format("[Flipbook]\nTexture = \"{}\"\n", Sheet));
    const FGuid Gone = FGuid::NewGuid();
    const FAssetId Lost = FReferenceTest::Write(
        Project, "Lost.asset", "Flipbook", FString::Format("[Flipbook]\nTexture = \"{}\"\n", Gone));
    const FAuthoringCommandContext Context = FReferenceTest::MakeContext(Project);
    const FAssetLinks Found = LAssetCommandsLibrary::FindLinks(Context);
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        int32 Links = 0;
        for (const FAssetLink& Link : Found.Links)
        {
            Links += Link.Used == Entry.Id ? 1 : 0;
        }
        CHECK(Links == LAssetCommandsLibrary::FindUsers(Entry.Id, Context).References.Num());
    }
    const auto Has = [&Found](FAssetId Holder, FAssetId Used)
    {
        return Found.Links.ContainsByPredicate([&](const FAssetLink& Link) { return Link.From.Holder == Holder && Link.Used == Used; });
    };
    CHECK(Has(Walk, Sheet));
    CHECK(Has(Lost, FAssetId(Gone)));
}

TEST_CASE("A copy of an asset does not take over its users")
{
    MAuthoringTestProject Project;
    const FAssetId Sheet = FReferenceTest::Write(Project, "Sheet.asset", "Texture", "image");
    (void)FReferenceTest::Write(Project, "Walk.asset", "Flipbook", FString::Format("[Flipbook]\nTexture = \"{}\"\n", Sheet));
    const TResult<FCommandResult> Copied = Project.Run("asset.duplicate Sheet");
    REQUIRE(Copied.IsOk());
    const FAssetId Copy = FAssetId(Copied->Asset);
    CHECK(Copy != Sheet);
    CHECK(LAssetCommandsLibrary::FindUsers(Copy, FReferenceTest::MakeContext(Project)).IsEmpty());
    CHECK(Project.Run("asset.delete Sheet_2").IsOk());
}
