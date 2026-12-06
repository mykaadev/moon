#pragma once

#include "CoreMinimal.h"

// The meshes one scene draws, kept by the renderer from frame to frame: its own copy, in the
// records the GPU reads, changed at once by each call. A mesh fills one primitive, and each of its
// runs of triangles one section; sections of the same run share a batch, which is one draw. Freed
// records are given out again at once and never compacted. What changed since the GPU was last
// sent the scene is listed, so only that is sent. A mesh placed somewhere else within MovingWindow
// changes of its last move is moving lately: it leaves the still shadow casters until it stays put
// for that long
//
//     Scene.Set(Slot, Mesh, Sections, Primitive);
//     Upload(Scene.GetChangedPrimitives(), Scene.GetChangedSections());
//     Scene.FinishChanges();
class MInstanceScene final
{
public: // Types
    /** One placed mesh as the GPU reads it */
    struct FPrimitive final
    {
        /** Mesh to world space as three rows of a 3x4 matrix; the last column is its place relative to the world's origin */
        float Rows[3][4] = {};

        /** The sphere around it in the world: center and radius */
        float Sphere[4] = {};

        /** Multiplies its materials' base color */
        float Tint[3] = {1.0f, 1.0f, 1.0f};

        /** Multiplies the light its materials give off */
        float EmissiveScale = 1.0f;

        /** The number its caller gave it, which lasts from frame to frame */
        uint32 Id = 0;

        /** FlagCastsShadows, FlagMoved, FlagMirrored and FlagMovingLately */
        uint32 Flags = 0;

        /** Which cell of its materials' numbered images it shows */
        uint32 Cell = 0;

        /** The frame it was last sent to the GPU in, for the view of what was sent */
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
    };

    /** One draw: every section of one run of one mesh, drawn the same way */
    struct FBatch final
    {
        /** The mesh page that holds the run, and where the mesh's vertices start in it */
        int32 Page = 0;
        int32 VertexOffset = 0;

        /** The run's indices, where they start in the page */
        uint32 FirstIndex = 0;
        uint32 IndexCount = 0;

        /** How it is drawn, as State* bits */
        uint8 State = 0;

        /** How many sections it has; 0 for a free batch */
        int32 Count = 0;
    };

    /** A run of a mesh's triangles, as a placed mesh is given them */
    struct FMeshSection final
    {
        /** Its draw: Count is not read */
        FBatch Batch;

        /** Its material's slot in the material buffer */
        uint32 Material = 0;

        /** Its level of detail in the low 8 bits, how many levels its mesh has in the next 8 */
        uint32 Lod = 0;
    };

    /** A sphere in the world */
    struct FSphere final
    {
        /** Its center, relative to the world's origin */
        FVector Center;

        /** Its radius */
        float Radius = 0.0f;
    };

public: // Functions
    /** An empty scene with a number no other scene had */
    MInstanceScene();

    /** The primitive of Mesh moved by Transform, its base color times Tint's red, green and blue and its light times EmissiveScale, showing the cell Cell; bCastShadows, bMoved and Id as a placed mesh has them */
    [[nodiscard]] static FPrimitive MakePrimitive(const class MStaticMesh& Mesh, const FTransform& Transform, FColor Tint, bool bCastShadows, float EmissiveScale, int32 Cell, bool bMoved, uint32 Id);

    /** Adds Mesh's runs of triangles to OutSections */
    static void GetSections(const class MStaticMesh& Mesh, TArray<FMeshSection>& OutSections);

    /** Puts the mesh Mesh, its runs Sections, placed as Primitive says, into Slot, in place of what was there. Mesh is only held, so it lasts while drawn */
    void Set(int32 Slot, const TSharedPtr<const class MStaticMesh>& Mesh, TArrayView<const FMeshSection> Sections, const FPrimitive& Primitive);

    /** Empties Slot; an empty slot stays empty */
    void Remove(int32 Slot);

    /** Adds a mesh like Set, for this frame only: RemoveTransients takes it out again */
    void AddTransient(const TSharedPtr<const class MStaticMesh>& Mesh, TArrayView<const FMeshSection> Sections, const FPrimitive& Primitive);

    /** Takes out every mesh AddTransient added */
    void RemoveTransients();

    /** Ends what the GPU was sent: the changed lists start empty, and the changed casters move to GetChangedCasters */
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

    /** The numbers of the batches that have sections, by page, then state, then first index, so a page's draws lie side by side and within it those of each state */
    [[nodiscard]] TArrayView<const int32> GetBatchOrder();

    /** The primitives and sections changed since FinishChanges, each once */
    [[nodiscard]] TArrayView<const int32> GetChangedPrimitives() const { return ChangedPrimitives; }
    [[nodiscard]] TArrayView<const int32> GetChangedSections() const { return ChangedSections; }

    /** The spheres of the still shadow casters that came, went or changed before the last FinishChanges and after the one before it: where each was, and where each is. A caster that starts moving is listed where it was, one that stops where it is */
    [[nodiscard]] TArrayView<const FSphere> GetChangedCasters() const { return FinishedCasters; }

    /** How many sections are drawn, and how many of them cast shadows */
    [[nodiscard]] int32 GetSectionCount() const { return SectionCount; }
    [[nodiscard]] int32 GetCasterCount() const { return CasterCount; }

    /** How many shadow casters were moving lately when the last FinishChanges was called */
    [[nodiscard]] int32 GetMovingCasterCount() const { return MovingCasterCount; }

public: // Variables
    /** A primitive flag: it casts the sun's shadows */
    static constexpr uint32 FlagCastsShadows = 1;

    /** A primitive flag: it moved this step */
    static constexpr uint32 FlagMoved = 2;

    /** A primitive flag: its transform mirrors it, which turns its triangles' winding around */
    static constexpr uint32 FlagMirrored = 4;

    /** A primitive flag: it moved lately, so the kept shadow map leaves it out and it is drawn over that map each frame */
    static constexpr uint32 FlagMovingLately = 8;

    /** A mesh placed somewhere else within this many FinishChanges of its last move is moving lately, and stops after this many without a move */
    static constexpr uint64 MovingWindow = 8;

    /** A batch state bit: its material cuts out pixels below an alpha cutoff */
    static constexpr uint8 StateMasked = 1;

    /** A batch state bit: its material shows both sides of each triangle */
    static constexpr uint8 StateTwoSided = 2;

    /** A batch state bit: its primitives' transforms mirror them */
    static constexpr uint8 StateMirrored = 4;

    /** The primitive of a free section */
    static constexpr uint32 FreeRecord = 0xFFFFFFFFu;

private: // Functions
    /** Puts Mesh into the primitive record Index, which may hold another mesh */
    void Place(int32 Index, const TSharedPtr<const class MStaticMesh>& Mesh, TArrayView<const FMeshSection> Sections, const FPrimitive& Primitive);

    /** Frees the primitive record Index and its sections */
    void Free(int32 Index);

    /** Frees the sections of the primitive record Index */
    void FreeSections(int32 Index);

    /** True when the primitive record Index already has Sections, drawn with the mirrored bit of Flags */
    [[nodiscard]] bool HasSameSections(int32 Index, TArrayView<const FMeshSection> InSections, uint32 Flags) const;

    /** A free primitive record, or a new one */
    int32 TakePrimitive();

    /** A free section record, or a new one */
    int32 TakeSection();

    /** Lists Index in Changed, once: its mark in Marks is 1 while listed */
    static void MarkChanged(int32 Index, TArray<int32>& Changed, TArray<uint8>& Marks);

    /** Lists where the primitive record Index is, when it casts shadows and is still, among the changed casters */
    void MarkCaster(int32 Index);

    /** The batch number for the run Batch, made the first time */
    int32 FindBatch(const FBatch& Batch);

private: // Variables
    /** The number no other scene had */
    uint64 Serial = 0;

    /** How many times FinishChanges was called */
    uint64 ChangeSerial = 0;

    /** By primitive record: what the GPU reads, the mesh held, its first section, and 1 while it is in ChangedPrimitives */
    TArray<FPrimitive> Primitives;
    TArray<TSharedPtr<const class MStaticMesh>> Meshes;
    TArray<int32> FirstSections;
    TArray<uint8> PrimitiveMarks;

    /** By primitive record: the ChangeSerial it was last placed somewhere else in */
    TArray<uint64> MoveSerials;

    /** By section record: what the GPU reads, the next section of its primitive, and 1 while it is in ChangedSections */
    TArray<FSection> Sections;
    TArray<int32> NextSections;
    TArray<uint8> SectionMarks;

    /** By batch number, and the number of each run */
    TArray<FBatch> Batches;
    TMap<uint64, int32> BatchNumbers;

    /** The batches with sections, in drawing order; made again when bOrderChanged */
    TArray<int32> BatchOrder;
    bool bOrderChanged = false;

    /** The free records and batch numbers, the last freed given out first */
    TArray<int32> FreePrimitives;
    TArray<int32> FreeSectionRecords;
    TArray<int32> FreeBatches;

    /** By the caller's slot: its primitive record, or IndexNone */
    TArray<int32> SlotRecords;

    /** The primitive records AddTransient filled */
    TArray<int32> Transients;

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

    /** The next scene's number */
    static inline uint64 NextSerial = 1;
};
