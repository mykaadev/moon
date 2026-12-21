#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FShadowCascade.h"

// The meshes one scene draws, kept by the renderer between frames in records the GPU reads
class MInstanceScene final
{
public: // Types
    /** One placed mesh as the GPU reads it */
    struct FPrimitive final
    {
        /** Mesh to world space as three rows of a 3x4 matrix, with the place in the last column */
        float Rows[3][4] = {};

        /** The sphere around it in the world: center and radius */
        float Sphere[4] = {};

        /** Multiplies its materials' base color */
        float Tint[3] = {1.0f, 1.0f, 1.0f};

        /** Multiplies the light its materials give off */
        float EmissiveScale = 1.0f;

        /** The number its caller gave it, which lasts from frame to frame */
        uint32 Id = 0;

        /** FlagCastsShadows, FlagMoved, FlagMirrored, FlagMovingLately and FlagKeepsRoundEdges */
        uint32 Flags = 0;

        /** Which cell of its materials' numbered images it shows */
        uint32 Cell = 0;

        /** The frame the GPU copy last received it in, written by the upload alone */
        uint32 UploadFrame = 0;
    };

    /** One run of a placed mesh's triangles as the GPU reads it */
    struct FSection final
    {
        /** Its primitive; FreeRecord where the section is free */
        uint32 Primitive = FreeRecord;

        /** Its batch */
        uint32 Batch = 0;

        /** Its material's slot in the material buffer */
        uint32 Material = 0;

        /** Its level of detail in the low 8 bits, how many levels its mesh has in the next 8 */
        uint32 Lod = 0;

        /** Where the bits start that say which of its clusters the camera saw, in words of 32 */
        uint32 SeenClusters = 0;
    };

    /** A run of a mesh's triangles, as a placed mesh is given them */
    struct FMeshSection final
    {
        /** The mesh page that holds the run, and where the mesh's vertices start in it */
        int32 Page = 0;
        int32 VertexOffset = 0;

        /** The run's indices, where they start in the page */
        uint32 FirstIndex = 0;
        uint32 IndexCount = 0;

        /** How its material draws it, as StateMasked and StateTwoSided bits */
        uint8 State = 0;

        /** Its material's slot in the material buffer */
        uint32 Material = 0;

        /** Its level of detail in the low 8 bits, how many levels its mesh has in the next 8 */
        uint32 Lod = 0;

        /** How far its level strays from the full mesh, in centimeters */
        float LodError = 0.0f;
        float NextLodError = 0.0f;

        /** The lowest corner of the box around its part, in the mesh's own space */
        FVector Corner;

        /** Where the clusters of its triangles are in GPU memory, and how many; 0 to always draw it whole */
        uint64 Clusters = 0;
        uint32 ClusterCount = 0;

        /** What holds for its clusters, as ConeCamera, ConeShadow, HasLevels and Replaced bits */
        uint32 ClusterFlags = 0;

        /** The most of its clusters that one view can show: those of the full mesh */
        uint32 MostShown = 0;

        /** Where the groups and the blocks of its clusters are in GPU memory, and how many groups */
        uint64 Groups = 0;
        uint64 Blocks = 0;
        uint32 GroupCount = 0;

        /** The sphere around the spheres of all its groups, in the mesh's own space */
        FVector DetailCenter;
        float DetailRadius = 0.0f;
    };

    /** One draw: every section of one run of one mesh, drawn the same way */
    struct FBatch final
    {
        /** The run, its State with its primitives' StateMirrored bit */
        FMeshSection Run;

        /** How many sections it has; 0 for a free batch */
        int32 Count = 0;
    };

    /** A sphere in the world */
    struct FSphere final
    {
        /** Its center, relative to the world's origin */
        FVector Center;

        /** Its radius */
        float Radius = 0.0f;
    };

    /** What a kept shadow map was last drawn for */
    struct FKeptMap final
    {
        /** The cascade it was drawn for, whose key it keeps */
        FShadowCascade Cascade;

        /** The scene whose casters it holds, and that scene's change serial when it was drawn */
        uint64 Scene = 0;
        uint64 Changes = 0;

        /** The level-of-detail error its casters were drawn with, in its texels */
        float LodTexels = -1.0f;
    };

public: // Functions
    /** An empty scene named InSerial, a number no other scene has */
    explicit MInstanceScene(uint64 InSerial);

    /** The primitive of Mesh's part Part, or of its body for -1 */
    [[nodiscard]] static FPrimitive MakePrimitive(
        const class MStaticMesh& Mesh, int32 Part, const struct FRenderMesh& Instance);

    /** The triangle runs of Mesh's part Part, or its body for -1, as Set takes them */
    [[nodiscard]] static TArray<FMeshSection> MakeSections(
        const class MStaticMesh& Mesh, int32 Part, const class MMaterial* Material);

    /** Puts Mesh into primitive record Slot; Mesh and Material are only held, so must outlive it */
    void Set(int32 Slot, const TSharedPtr<const class MStaticMesh>& Mesh,
        const TSharedPtr<const class MMaterial>& Material, TArrayView<const FMeshSection> Sections,
        const FPrimitive& Primitive);

    /** Empties Slot; an empty slot stays empty */
    void Remove(int32 Slot);

    /** Empties every slot, as Remove does each, so the GPU's copy is sent the change like any other */
    void RemoveAll();

    /** Ends what the GPU was sent: the changed lists start empty */
    void FinishChanges();

    /** The number no other scene had */
    [[nodiscard]] uint64 GetSerial() const { return Serial; }

    /** How many times FinishChanges was called */
    [[nodiscard]] uint64 GetChangeSerial() const { return ChangeSerial; }

    /** Every primitive and section, by record; free ones too */
    [[nodiscard]] TArrayView<const FPrimitive> GetPrimitives() const { return Primitives; }
    [[nodiscard]] TArrayView<const FSection> GetSections() const { return Sections; }

    /** Every batch, by number; free ones have no sections */
    [[nodiscard]] TArrayView<const FBatch> GetBatches() const { return Batches; }

    /** The numbers of batches with sections, by page, then state, then first index */
    [[nodiscard]] TArrayView<const int32> GetBatchOrder();

    /** The primitives and sections changed since FinishChanges, each once */
    [[nodiscard]] TArrayView<const int32> GetChangedPrimitives() const { return ChangedPrimitives; }
    [[nodiscard]] TArrayView<const int32> GetChangedSections() const { return ChangedSections; }

    /** Spheres of still casters that changed in the last FinishChanges, old and new places */
    [[nodiscard]] TArrayView<const FSphere> GetChangedCasters() const { return FinishedCasters; }

    /** The regions of Cascade's kept map to draw again now; all of them when the map is stale */
    [[nodiscard]] uint64 GetChangedRegions(
        const FKeptMap& Kept, const FShadowCascade& Cascade, const FVector& Eye, float LodTexels) const;

    /** How many sections are drawn, and how many of them cast shadows */
    [[nodiscard]] int32 GetSectionCount() const { return SectionCount; }
    [[nodiscard]] int32 GetCasterCount() const { return CasterCount; }

    /** How many words of 32 bits hold a bit for each cluster of each section */
    [[nodiscard]] int32 GetSeenWordCount() const { return SeenWordCount; }

    /** How many shadow casters were moving lately when the last FinishChanges was called */
    [[nodiscard]] int32 GetMovingCasterCount() const { return MovingCasterCount; }

public: // Variables
    /** A primitive flag: it casts the sun's shadows */
    static constexpr uint32 FlagCastsShadows = 1;

    /** A primitive flag: it moved this step */
    static constexpr uint32 FlagMoved = 2;

    /** A primitive flag: its transform mirrors it, which turns its triangles' winding around */
    static constexpr uint32 FlagMirrored = 4;

    /** A primitive flag: it moved lately, so it is drawn over the kept shadow map each frame */
    static constexpr uint32 FlagMovingLately = 8;

    /** A primitive flag: it is a cube whose round edges keep their width under any scale */
    static constexpr uint32 FlagKeepsRoundEdges = 16;

    /** How many FinishChanges after its last move a mesh counts as moving lately */
    static constexpr uint64 MovingWindow = 8;

    /** A batch state bit: its material shows both sides of each triangle */
    static constexpr uint8 StateTwoSided = 1;

    /** A batch state bit: its primitives' transforms mirror them */
    static constexpr uint8 StateMirrored = 2;

    /** A batch state bit: the material cuts out pixels below an alpha cutoff */
    static constexpr uint8 StateMasked = 4;

    /** A cluster flag: its material shows one side, so the camera skips clusters that face away */
    static constexpr uint32 ConeCamera = 1;

    /** A cluster flag: it closes a solid, so shadows skip clusters that face away from the light */
    static constexpr uint32 ConeShadow = 2;

    /** The cluster flag of a run that shows at any distance, as its clusters hold every level of detail */
    static constexpr uint32 HasLevels = 4;

    /** The cluster flag of a level made by hand that clusters with levels take the place of */
    static constexpr uint32 Replaced = 8;

    /** The primitive of a free section */
    static constexpr uint32 FreeRecord = 0xFFFFFFFFu;

private: // Functions
    /** Frees the sections of the primitive record Index */
    void FreeSections(int32 Index);

    /** Gives the primitive in Slot a section record per section */
    void AddSections(int32 Slot, TArrayView<const FMeshSection> InSections, uint32 Flags);

    /** True when the primitive record Index already has Sections */
    [[nodiscard]] bool HasSameSections(int32 Index, TArrayView<const FMeshSection> InSections, uint32 Flags) const;

    /** True when A and B have the same transform, sphere and cell, bit for bit */
    [[nodiscard]] static bool HasSamePlace(const FPrimitive& A, const FPrimitive& B);

    /** Makes the primitive record Index, and those before it, when it does not exist yet */
    void AddPrimitives(int32 Index);

    /** A free section record, or a new one */
    int32 TakeSection();

    /** The first of enough words in a row for a bit per cluster of ClusterCount */
    uint32 TakeSeenWords(uint32 ClusterCount);

    /** Gives back what TakeSeenWords gave for ClusterCount clusters */
    void FreeSeenWords(uint32 First, uint32 ClusterCount);

    /** Lists Index in Changed, once: its mark in Marks is 1 while listed */
    static void MarkChanged(int32 Index, TArray<int32>& Changed, TArray<uint8>& Marks);

    /** Lists the primitive record Index among the changed casters */
    void MarkCaster(int32 Index);

    /** The batch number for Section's run drawn with State, made the first time */
    int32 FindBatch(const FMeshSection& Section, uint8 State);

    /** The number that names Batch's run: its page, where its indices start in the page, and its state */
    [[nodiscard]] static uint64 GetBatchKey(int32 Page, uint32 FirstIndex, uint8 State);

private: // Variables
    /** The number no other scene had */
    uint64 Serial = 0;

    /** How many times FinishChanges was called */
    uint64 ChangeSerial = 0;

    /** By primitive record: GPU data, held mesh and material, first section, and a changed flag */
    TArray<FPrimitive> Primitives;
    TArray<TSharedPtr<const class MStaticMesh>> Meshes;
    TArray<TSharedPtr<const class MMaterial>> Materials;
    TArray<int32> FirstSections;
    TArray<uint8> PrimitiveMarks;

    /** By primitive record: the ChangeSerial it was last placed somewhere else in */
    TArray<uint64> MoveSerials;

    /** By section record: GPU data, the next section of its primitive, and a changed flag */
    TArray<FSection> Sections;
    TArray<int32> NextSections;
    TArray<uint8> SectionMarks;

    /** By batch number, and the number of each run */
    TArray<FBatch> Batches;
    TMap<uint64, int32> BatchNumbers;

    /** The batches with sections, in drawing order; made again when bOrderChanged */
    TArray<int32> BatchOrder;
    bool bOrderChanged = false;

    /** The free section records and batch numbers, the last freed given out first */
    TArray<int32> FreeSectionRecords;
    TArray<int32> FreeBatches;

    /** How many words hold the clusters' bits, and by run length the first words of the free runs */
    int32 SeenWordCount = 0;
    TMap<uint32, TArray<uint32>> FreeSeenRuns;

    /** The primitive records moving lately, each once */
    TArray<int32> MovingRecords;

    /** What changed since FinishChanges */
    TArray<int32> ChangedPrimitives;
    TArray<int32> ChangedSections;
    TArray<FSphere> ChangedCasters;

    /** The changed casters the last FinishChanges ended */
    TArray<FSphere> FinishedCasters;

    /** How many sections are drawn, and how many of them cast shadows */
    int32 SectionCount = 0;
    int32 CasterCount = 0;

    /** How many shadow casters were moving lately when FinishChanges was last called */
    int32 MovingCasterCount = 0;
};
