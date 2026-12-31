#pragma once

#include "Assets/Images/Types/FGrayImage.h"
#include "Assets/Images/Types/FImage.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Types/AssetsTypes.h"
#include "Assets/Types/FAssetSettings.h"
#include "Assets/Types/FImageChange.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"

// Reads mesh and height map CPU data once each and shares it, and keeps data made in code; main thread only
class MAssetLoader final
{
public: // Functions
    /** Makes a loader of the assets InRegistry knows */
    MAssetLoader(const class MAssetRegistry& InRegistry, class MJobSystem* InJobs, const FAssetSettings& InSettings = {});

    MAssetLoader(const MAssetLoader&) = delete;
    MAssetLoader& operator=(const MAssetLoader&) = delete;

    /** Starts reading the mesh Id on a worker unless it is read, being read or failed */
    void RequestMeshData(FAssetId Id, bool bWithImages = false);

    /** The mesh Id when it is read, else null */
    [[nodiscard]] TSharedPtr<const FMeshData> FindMeshData(FAssetId Id) const;

    /** Gets the mesh Id, waiting for or doing its read when needed */
    [[nodiscard]] TResult<TSharedPtr<const FMeshData>> LoadMeshData(FAssetId Id, bool bWithImages = false);

    /** Makes Data, built in code, the mesh Id; it has no images and only Release forgets it.
     * Drawing cuts it into clusters: for a large one, call LMeshClustersLibrary::Cut on a worker first. A copy of another
     * mesh with other materials alone comes with Shape, what GetShape gave for that mesh; it costs little to draw */
    void AddMeshData(FAssetId Id, FMeshData Data, uint64 Shape = 0);

    /** The number of the triangles of mesh Id, which only copies of them share; 0 when it is not read */
    [[nodiscard]] uint64 GetShape(FAssetId Id) const;

    /** The heights of the image Id, read now the first time. Fails, each time, when it cannot be read */
    [[nodiscard]] TResult<TSharedPtr<const FGrayImage>> LoadHeightMap(FAssetId Id);

    /** Makes Image, made in code, the height map Id */
    void AddHeightMap(FAssetId Id, FGrayImage Image);

    /** Makes Image, RGBA8 pixels of one size made in code, the image Id; again with the same size, changes all pixels */
    TResult<void> AddImage(FAssetId Id, FImage Image);

    /** Writes Part into the image made in code Id, from the pixel X, Y; what lies outside is left out */
    TResult<void> ChangeImage(FAssetId Id, const FImage& Part, int32 X, int32 Y);

    /** The image made in code Id, until the next one is added or released; null when there is none */
    [[nodiscard]] const FImage* FindImage(FAssetId Id) const;

    /** What changed in the images made in code since the last call, handed over once */
    [[nodiscard]] TArray<FImageChange> TakeImageChanges();

    /** Counts one more holder of Id; worlds that make the same data share it this way */
    void Acquire(FAssetId Id);

    /** Counts one holder of Id fewer; at none, forgets code-made data and TakeRemoved lists it */
    void Release(FAssetId Id);

    /** The ids that Release forgot since the last call, handed over once */
    [[nodiscard]] TArray<FAssetId> TakeRemoved();

    /** The meshes read since the last call whose cooked file is missing or old, handed over once */
    [[nodiscard]] TArray<FAssetId> TakeUncooked();

    /** Hands over the mesh Id's images once; unset while being read or when the read failed */
    [[nodiscard]] TOptional<TArray<FImage>> TakeImages(FAssetId Id);

    /** Reads the mesh or height map Id again, also after a failure; holders keep the old data */
    void Reload(FAssetId Id, bool bWithImages = false);

    /** How many times a mesh got new data; a holder that saw the same count knows nothing changed */
    [[nodiscard]] uint32 GetMeshReadCount() const { return MeshReads; }

    /** Forgets file data nothing else holds, and failed assets so they are tried again */
    void ReleaseUnused();

    /** Takes the reads that workers finished, and logs their warnings and failures */
    void Update();

    /** True while a worker reads a mesh */
    [[nodiscard]] bool IsLoading() const;

    /** True while a worker reads the mesh Id */
    [[nodiscard]] bool IsLoading(FAssetId Id) const;

private:
    /** A mesh that was asked for: its data, or why it failed, and a read that may be running */
    struct FMeshEntry final
    {
        /** The data, once read */
        TSharedPtr<const FMeshData> Data;

        /** The number of its triangles, as GetShape gives it */
        uint64 Shape = 0;

        /** The decoded images, until they are taken */
        TOptional<TArray<FImage>> Images;

        /** Why it cannot be read, a full sentence; empty when it can */
        FString Error;

        /** True when the data was made in code, so there is no file to read it from */
        bool bMadeInCode = false;

        /** The running read, or an empty handle */
        FJobHandle Job;

        /** What the running read hands back, written by its job; null when none runs */
        TSharedPtr<struct FMeshRead> Read;
    };

    /** A height map that was asked for */
    struct FHeightMapEntry final
    {
        /** The heights, once read */
        TSharedPtr<const FGrayImage> Image;

        /** Why it cannot be read, a full sentence; empty when it can */
        FString Error;

        /** True when the heights were made in code, so there is no file to read them from */
        bool bMadeInCode = false;
    };

    /** An image made in code */
    struct FImageEntry final
    {
        /** The pixels of its full size */
        FImage Image;

        /** What changed since the changes were taken */
        FImageChange Change;
    };

    /** Notes that Area of Entry changed */
    static void NoteChange(FImageEntry& Entry, const FImageArea& Area);

    /** Starts the read of mesh Id into Entry on a worker */
    void StartRead(FAssetId Id, FMeshEntry& Entry, bool bData, bool bImages);

    /** Fills Read from the cooked data in CookedDirectory if given, then from the source File */
    static void ReadOnWorker(
        struct FMeshRead& Read, FStringView File, FStringView CookedDirectory, const FMeshData* Earlier,
        class MJobSystem* Workers);

    /** Fills Read from the data cooked for File in Directory when it matches File as it is now */
    static void ReadCooked(struct FMeshRead& Read, FStringView File, FStringView Directory);

    /** Takes the finished read of Entry, the mesh Id, and logs what it found */
    void FinishRead(FAssetId Id, FMeshEntry& Entry);

private: // Variables
    /** Finds the files of assets; the loader's creator owns it */
    const class MAssetRegistry& Registry;

    /** Runs the reads, or null to read on the calling thread; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** The meshes asked for, by asset */
    TMap<FAssetId, FMeshEntry> Meshes;

    /** The height maps asked for, by asset */
    TMap<FAssetId, FHeightMapEntry> HeightMaps;

    /** The images made in code, by asset */
    TMap<FAssetId, FImageEntry> CodeImages;

    /** How many reads took everything from cooked data */
    int32 CookedHits = 0;

    /** False to read models from their sources only */
    bool bReadCooked = true;

    /** How many reads of a model that can be cooked read some of it from its source */
    int32 CookedMisses = 0;

    /** How many holders each acquired id has */
    TMap<FAssetId, int32> Holders;

    /** The ids made in code that were removed, until they are taken */
    TArray<FAssetId> Removed;

    /** The meshes whose cooked file is missing or old, until they are taken */
    TArray<FAssetId> Uncooked;

    /** How many times a mesh got new data */
    uint32 MeshReads = 0;

    /** The number that the next triangles get */
    uint64 NextShape = 1;
};
