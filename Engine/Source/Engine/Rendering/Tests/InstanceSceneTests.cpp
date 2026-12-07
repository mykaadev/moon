#include "Rendering/MInstanceScene.h"

#include <doctest/doctest.h>

// Makes the runs and primitives the instance scene tests place
class FInstanceSceneTestLibrary final
{
public: // Functions
    FInstanceSceneTestLibrary() = delete;

    /** A run of Page starting at FirstIndex, drawn with State */
    static MInstanceScene::FMeshSection MakeSection(
        int32 Page, uint32 FirstIndex, uint8 State = MInstanceScene::StateTwoSided)
    {
        return {.Page = Page,
            .VertexOffset = 0,
            .FirstIndex = FirstIndex,
            .IndexCount = 36,
            .State = State,
            .Material = 0,
            .Lod = 1u << 8};
    }

    /** A primitive at X with Flags */
    static MInstanceScene::FPrimitive MakePrimitive(float X, uint32 Flags = MInstanceScene::FlagCastsShadows)
    {
        MInstanceScene::FPrimitive Primitive;
        Primitive.Sphere[0] = X;
        Primitive.Sphere[3] = 50.0f;
        Primitive.Rows[0][3] = X;
        Primitive.Flags = Flags;
        return Primitive;
    }

    /** The batch count of the run of Page starting at FirstIndex, drawn with State; 0 when no batch has it */
    static int32 GetCount(
        const MInstanceScene& Scene, int32 Page, uint32 FirstIndex, uint8 State = MInstanceScene::StateTwoSided)
    {
        for (const MInstanceScene::FBatch& Batch : Scene.GetBatches())
        {
            if (Batch.Count > 0 && Batch.Run.Page == Page && Batch.Run.FirstIndex == FirstIndex && Batch.Run.State == State)
            {
                return Batch.Count;
            }
        }
        return 0;
    }
};

TEST_CASE("Sections of the same run share a batch, and freed records and batches are given out again at once")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Two[] = {
        FInstanceSceneTestLibrary::MakeSection(0, 0), FInstanceSceneTestLibrary::MakeSection(0, 36)};
    const MInstanceScene::FMeshSection One[] = {FInstanceSceneTestLibrary::MakeSection(0, 0)};
    Scene.Set(0, nullptr, Two, FInstanceSceneTestLibrary::MakePrimitive(0.0f));
    Scene.Set(1, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(100.0f));
    CHECK(Scene.GetSectionCount() == 3);
    CHECK(Scene.GetCasterCount() == 3);
    CHECK(FInstanceSceneTestLibrary::GetCount(Scene, 0, 0) == 2);
    CHECK(FInstanceSceneTestLibrary::GetCount(Scene, 0, 36) == 1);
    CHECK(Scene.GetBatchOrder().Num() == 2);

    // Slot 0 goes: its second run's batch is left empty and free, and its records are free
    Scene.Remove(0);
    CHECK(Scene.GetSectionCount() == 1);
    CHECK(FInstanceSceneTestLibrary::GetCount(Scene, 0, 0) == 1);
    CHECK(FInstanceSceneTestLibrary::GetCount(Scene, 0, 36) == 0);
    CHECK(Scene.GetBatchOrder().Num() == 1);
    Scene.Remove(0);
    CHECK(Scene.GetSectionCount() == 1);

    // The slot filled again takes the freed section records and batch: the scene does not grow
    Scene.Set(0, nullptr, Two, FInstanceSceneTestLibrary::MakePrimitive(200.0f));
    CHECK(Scene.GetPrimitives().Num() == 2);
    CHECK(Scene.GetSections().Num() == 3);
    CHECK(Scene.GetBatches().Num() == 2);
    CHECK(Scene.GetPrimitives()[0].Sphere[0] == 200.0f);
}

TEST_CASE("A page's cut-out batches come after all its plain ones, so its shadows draw in two runs")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Mixed[] = {
        FInstanceSceneTestLibrary::MakeSection(0, 0, MInstanceScene::StateMasked),
        FInstanceSceneTestLibrary::MakeSection(0, 36, 0),
        FInstanceSceneTestLibrary::MakeSection(0, 72, MInstanceScene::StateMasked | MInstanceScene::StateTwoSided),
        FInstanceSceneTestLibrary::MakeSection(0, 108, MInstanceScene::StateTwoSided),
        FInstanceSceneTestLibrary::MakeSection(0, 144, MInstanceScene::StateMasked | MInstanceScene::StateMirrored),
        FInstanceSceneTestLibrary::MakeSection(0, 180, MInstanceScene::StateTwoSided | MInstanceScene::StateMirrored),
    };
    Scene.Set(0, nullptr, Mixed, FInstanceSceneTestLibrary::MakePrimitive(0.0f));
    const TArrayView<const int32> Order = Scene.GetBatchOrder();
    REQUIRE(Order.Num() == 6);
    int32 Switches = 0;
    for (int32 Index = 1; Index < Order.Num(); ++Index)
    {
        const bool bMasked = (Scene.GetBatches()[Order[Index]].Run.State & MInstanceScene::StateMasked) != 0;
        const bool bBeforeMasked = (Scene.GetBatches()[Order[Index - 1]].Run.State & MInstanceScene::StateMasked) != 0;
        Switches += bMasked != bBeforeMasked ? 1 : 0;
    }
    CHECK(Switches == 1);
    CHECK((Scene.GetBatches()[Order[0]].Run.State & MInstanceScene::StateMasked) == 0);
}

TEST_CASE("A placed mesh that only moves changes its primitive alone, and one that turns mirrored moves to the "
          "mirrored batch")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection One[] = {FInstanceSceneTestLibrary::MakeSection(0, 0)};
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(0.0f));
    CHECK(Scene.GetChangedPrimitives().Num() == 1);
    CHECK(Scene.GetChangedSections().Num() == 1);
    Scene.FinishChanges();

    // Moved twice before the GPU hears of it: one primitive is listed, once
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(10.0f));
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(20.0f));
    CHECK(Scene.GetChangedPrimitives().Num() == 1);
    CHECK(Scene.GetChangedSections().IsEmpty());
    Scene.FinishChanges();

    // Mirrored, its run winds the other way, so it is drawn in a batch of its own
    Scene.Set(0, nullptr, One,
        FInstanceSceneTestLibrary::MakePrimitive(
            20.0f, MInstanceScene::FlagCastsShadows | MInstanceScene::FlagMirrored));
    CHECK(Scene.GetChangedSections().Num() == 1);
    CHECK(FInstanceSceneTestLibrary::GetCount(Scene, 0, 0) == 0);
    CHECK(
        FInstanceSceneTestLibrary::GetCount(Scene, 0, 0, MInstanceScene::StateTwoSided | MInstanceScene::StateMirrored)
        == 1);
}

TEST_CASE("Finished changes start the lists empty and pass on the casters that changed")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection One[] = {FInstanceSceneTestLibrary::MakeSection(0, 0)};
    CHECK(Scene.GetSerial() == 1);
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(0.0f));
    Scene.Set(1, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(100.0f, 0));
    CHECK(Scene.GetChangedCasters().IsEmpty());
    Scene.FinishChanges();
    CHECK(Scene.GetChangeSerial() == 1);
    CHECK(Scene.GetChangedPrimitives().IsEmpty());
    REQUIRE(Scene.GetChangedCasters().Num() == 1);
    CHECK(Scene.GetChangedCasters()[0].Center.X == 0.0f);
    for (uint64 Frame = 0; Frame < MInstanceScene::MovingWindow; ++Frame)
    {
        Scene.FinishChanges();
    }

    // Left put for longer than the moving window, a moved caster passes on where it was and where it is; a mesh that
    // casts nothing passes on none
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(30.0f));
    Scene.Set(1, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(130.0f, 0));
    Scene.FinishChanges();
    REQUIRE(Scene.GetChangedCasters().Num() == 2);
    CHECK(Scene.GetChangedCasters()[0].Center.X == 0.0f);
    CHECK(Scene.GetChangedCasters()[1].Center.X == 30.0f);
    Scene.FinishChanges();
    CHECK(Scene.GetChangedCasters().IsEmpty());
}

TEST_CASE("A caster that keeps moving leaves the still casters where it started, and joins them once where it stops")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection One[] = {FInstanceSceneTestLibrary::MakeSection(0, 0)};
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(0.0f));
    Scene.Set(1, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(500.0f));
    Scene.FinishChanges();

    // Moved the next frame, it moves lately: the still casters hear only where it was, and it is a moving caster from
    // then on
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(10.0f));
    CHECK((Scene.GetPrimitives()[0].Flags & MInstanceScene::FlagMovingLately) != 0);
    Scene.FinishChanges();
    REQUIRE(Scene.GetChangedCasters().Num() == 1);
    CHECK(Scene.GetChangedCasters()[0].Center.X == 0.0f);
    CHECK(Scene.GetMovingCasterCount() == 1);

    // While it keeps moving, or is sent again where it is, the still casters hear nothing, though the GPU is sent it
    for (int32 Frame = 1; Frame <= 3; ++Frame)
    {
        Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(10.0f + static_cast<float>(Frame)));
        CHECK(Scene.GetChangedPrimitives().Num() == 1);
        Scene.FinishChanges();
        CHECK(Scene.GetChangedCasters().IsEmpty());
    }
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(13.0f));
    Scene.FinishChanges();
    CHECK(Scene.GetChangedCasters().IsEmpty());

    // Put for the whole window, it joins the still casters once, where it stopped, and the GPU is sent it still
    TArray<float> Joined;
    for (uint64 Frame = 0; Frame <= MInstanceScene::MovingWindow + 2; ++Frame)
    {
        Scene.FinishChanges();
        for (const MInstanceScene::FSphere& Sphere : Scene.GetChangedCasters())
        {
            Joined.Add(Sphere.Center.X);
        }
    }
    REQUIRE(Joined.Num() == 1);
    CHECK(Joined[0] == 13.0f);
    CHECK((Scene.GetPrimitives()[0].Flags & MInstanceScene::FlagMovingLately) == 0);
    CHECK(Scene.GetMovingCasterCount() == 0);

    // A moving caster taken away leaves nothing for the still casters to hear
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(20.0f));
    Scene.FinishChanges();
    Scene.Set(0, nullptr, One, FInstanceSceneTestLibrary::MakePrimitive(30.0f));
    Scene.FinishChanges();
    Scene.Remove(0);
    Scene.FinishChanges();
    CHECK(Scene.GetChangedCasters().IsEmpty());
}

TEST_CASE("A still caster that shows another cell or turns cut out is a changed caster where it stands, so the kept "
          "shadow map draws it again")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Solid[] = {FInstanceSceneTestLibrary::MakeSection(0, 0)};
    const MInstanceScene::FMeshSection Masked[] = {
        FInstanceSceneTestLibrary::MakeSection(0, 0, MInstanceScene::StateTwoSided | MInstanceScene::StateMasked)};
    Scene.Set(0, nullptr, Solid, FInstanceSceneTestLibrary::MakePrimitive(40.0f));
    for (uint64 Frame = 0; Frame <= MInstanceScene::MovingWindow; ++Frame)
    {
        Scene.FinishChanges();
    }

    // Sent again as it was, it changes nothing
    Scene.Set(0, nullptr, Solid, FInstanceSceneTestLibrary::MakePrimitive(40.0f));
    Scene.FinishChanges();
    CHECK(Scene.GetChangedCasters().IsEmpty());

    // Showing another cell in the same place, it is heard where it stands and stays a still caster
    MInstanceScene::FPrimitive Celled = FInstanceSceneTestLibrary::MakePrimitive(40.0f);
    Celled.Cell = 3;
    Scene.Set(0, nullptr, Solid, Celled);
    Scene.FinishChanges();
    REQUIRE(!Scene.GetChangedCasters().IsEmpty());
    for (const MInstanceScene::FSphere& Sphere : Scene.GetChangedCasters())
    {
        CHECK(Sphere.Center.X == 40.0f);
    }
    CHECK((Scene.GetPrimitives()[0].Flags & MInstanceScene::FlagMovingLately) == 0);
    for (uint64 Frame = 0; Frame <= MInstanceScene::MovingWindow; ++Frame)
    {
        Scene.FinishChanges();
    }

    // Its material turned cut out, it is heard again, in the cut-out batch
    Scene.Set(0, nullptr, Masked, Celled);
    Scene.FinishChanges();
    REQUIRE(!Scene.GetChangedCasters().IsEmpty());
    CHECK(Scene.GetChangedCasters()[0].Center.X == 40.0f);
    CHECK(FInstanceSceneTestLibrary::GetCount(Scene, 0, 0, MInstanceScene::StateTwoSided | MInstanceScene::StateMasked)
        == 1);
    CHECK(FInstanceSceneTestLibrary::GetCount(Scene, 0, 0) == 0);
}

TEST_CASE("Batches are ordered by page, then state, then first index, and removing every slot empties the scene")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Masked[] = {
        FInstanceSceneTestLibrary::MakeSection(1, 0, MInstanceScene::StateMasked)};
    const MInstanceScene::FMeshSection Late[] = {FInstanceSceneTestLibrary::MakeSection(0, 72)};
    const MInstanceScene::FMeshSection Early[] = {FInstanceSceneTestLibrary::MakeSection(0, 0)};
    Scene.Set(0, nullptr, Masked, FInstanceSceneTestLibrary::MakePrimitive(0.0f));
    Scene.Set(1, nullptr, Late, FInstanceSceneTestLibrary::MakePrimitive(10.0f));
    Scene.Set(2, nullptr, Early, FInstanceSceneTestLibrary::MakePrimitive(20.0f));
    const TArrayView<const int32> Order = Scene.GetBatchOrder();
    REQUIRE(Order.Num() == 3);
    CHECK(Scene.GetBatches()[Order[0]].Run.FirstIndex == 0);
    CHECK(Scene.GetBatches()[Order[0]].Run.Page == 0);
    CHECK(Scene.GetBatches()[Order[1]].Run.FirstIndex == 72);
    CHECK(Scene.GetBatches()[Order[2]].Run.Page == 1);
    Scene.RemoveAll();
    CHECK(Scene.GetSectionCount() == 0);
    CHECK(Scene.GetBatchOrder().IsEmpty());
    CHECK(Scene.GetChangedPrimitives().Num() == 3);
}
