#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Objects/MInstanceScene.h"

#include <doctest/doctest.h>

// Data the cluster tests share
class LClusterTestLibrary final
{
public: // Functions
    LClusterTestLibrary() = delete;

    /** The one run of a mesh that starts at FirstIndex and has ClusterCount clusters */
    [[nodiscard]] static MInstanceScene::FMeshSection MakeRun(uint32 FirstIndex, uint32 ClusterCount)
    {
        MInstanceScene::FMeshSection Run;
        Run.FirstIndex = FirstIndex;
        Run.IndexCount = ClusterCount * 384;
        Run.ClusterCount = ClusterCount;
        Run.Clusters = 4096ull + FirstIndex;
        return Run;
    }

    /** Places a mesh of Run at Slot of Scene */
    static void Place(MInstanceScene& Scene, int32 Slot, const MInstanceScene::FMeshSection& Run)
    {
        MInstanceScene::FPrimitive Primitive;
        Primitive.Sphere[3] = 100.0f;
        Scene.Set(Slot, nullptr, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Run, 1), Primitive);
    }
};

TEST_CASE("Each placed mesh has its own bits for the clusters the camera saw")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Run = LClusterTestLibrary::MakeRun(0, 40);
    LClusterTestLibrary::Place(Scene, 0, Run);
    LClusterTestLibrary::Place(Scene, 1, Run);
    CHECK(Scene.GetSeenWordCount() == 4);
    REQUIRE(Scene.GetSections().Num() == 2);
    CHECK(Scene.GetSections()[0].SeenClusters == 0);
    CHECK(Scene.GetSections()[1].SeenClusters == 2);

    // A mesh without clusters takes none
    LClusterTestLibrary::Place(Scene, 2, LClusterTestLibrary::MakeRun(50000, 0));
    CHECK(Scene.GetSeenWordCount() == 4);

    // Placed again somewhere else it keeps its bits
    MInstanceScene::FPrimitive Moved;
    Moved.Rows[0][3] = 500.0f;
    Scene.Set(1, nullptr, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Run, 1), Moved);
    CHECK(Scene.GetSeenWordCount() == 4);
    CHECK(Scene.GetSections()[1].SeenClusters == 2);
}

TEST_CASE("The bits of a removed mesh go to the next one of its size")
{
    MInstanceScene Scene(1);
    LClusterTestLibrary::Place(Scene, 0, LClusterTestLibrary::MakeRun(0, 64));
    LClusterTestLibrary::Place(Scene, 1, LClusterTestLibrary::MakeRun(50000, 65));
    CHECK(Scene.GetSeenWordCount() == 5);
    for (int32 Turn = 0; Turn < 10; ++Turn)
    {
        Scene.Remove(0);
        LClusterTestLibrary::Place(Scene, 0, LClusterTestLibrary::MakeRun(100000 + static_cast<uint32>(Turn) * 50000, 33));
    }
    CHECK(Scene.GetSeenWordCount() == 5);

    // No two sections share a bit
    TArray<uint8> Taken;
    Taken.SetNum(Scene.GetSeenWordCount(), 0);
    for (const MInstanceScene::FSection& Section : Scene.GetSections())
    {
        if (Section.Primitive == MInstanceScene::FreeRecord)
        {
            continue;
        }
        const uint32 Count = Scene.GetBatches()[static_cast<int32>(Section.Batch)].Run.ClusterCount;
        for (uint32 Word = 0; Word < (Count + 31) / 32; ++Word)
        {
            CHECK(Taken[static_cast<int32>(Section.SeenClusters + Word)]++ == 0);
        }
    }
}
