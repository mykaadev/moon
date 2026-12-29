#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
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

TEST_CASE("The links are the same as a search for each asset finds, and one to a missing asset stays")
{
    MAuthoringTestProject Project;
    const FAssetId Sheet = FReferenceTest::Write(Project, "Sheet.asset", "Texture", "image");
    const FAssetId Walk = FReferenceTest::Write(
        Project, "Walk.asset", "Flipbook", FString::Format("[Flipbook]\nTexture = \"{}\"\n", Sheet));
    const FGuid Gone = FGuid::NewGuid();
    const FAssetId Lost = FReferenceTest::Write(
        Project, "Lost.asset", "Flipbook", FString::Format("[Flipbook]\nTexture = \"{}\"\n", Gone));
    const FAssetId Bumps = FReferenceTest::Write(Project, "Bumps.asset", "Texture", "image");
    FAssetMeta Bumpy;
    Bumpy.Id = FAssetId::New();
    Bumpy.Type = "Texture";
    Bumpy.Sprites.NormalMap = Bumps;
    REQUIRE(LAssetFileLibrary::Save(LPathLibrary::Combine(Project.Content, "Bumpy.asset"), Bumpy, "image").IsOk());
    Project.ReadContentAgain();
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
    CHECK(Has(Bumpy.Id, Bumps));
}
