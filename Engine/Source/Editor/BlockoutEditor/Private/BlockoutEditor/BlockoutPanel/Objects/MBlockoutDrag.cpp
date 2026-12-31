#include "BlockoutEditor/BlockoutPanel/Objects/MBlockoutDrag.h"

#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutDraftsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutEditsLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "World/Objects/MWorld.h"

/** True when a face of Before looks the other way or covers nothing in After, such as the top of a box under its bottom */
static bool TurnsFaces(const FBlockoutSolid& Before, const FBlockoutSolid& After)
{
    for (int32 Face = 0; Face < Before.Faces.Num(); ++Face)
    {
        if (FVector::DotProduct(LBlockoutSolidsLibrary::GetNormal(Before, Face), LBlockoutSolidsLibrary::GetNormal(After, Face)) <= 0.0f)
        {
            return true;
        }
    }
    return false;
}

MBlockoutDrag::MBlockoutDrag(FBlockoutPanelData& InData, IEditorContext& InEditor, const FToolViewInput& Input)
    : Data(InData), Editor(InEditor), Before(InData.Selected.Entity.GetComponent<CBlockoutMeshComponent>().Solid), Start(InData.Selected.Location)
{
    if (!Data.Selected.Faces.IsEmpty())
    {
        bExtrude = Input.bShift;
        Axis = LBlockoutSolidsLibrary::GetWorldNormal(Before, Data.Hover.Faces[0], Data.Selected.Entity.ComputeWorldTransform());
        PullAxis = LBlockoutDraftsLibrary::GetPullAxis(Input, Axis);
    }
    Data.Hover = FBlockoutParts();
}

void MBlockoutDrag::Move(const FToolViewInput& Input)
{
    const FEntity Entity = Data.Selected.Entity;
    if (!Entity.IsValid() || !Entity.HasComponent<CBlockoutMeshComponent>())
    {
        return;
    }
    const FTransform Space = Entity.ComputeWorldTransform();
    const float Grid = Input.bCtrl ? 0.0f : Data.Settings.Grid;
    const TArray<int32> Points = LBlockoutEditsLibrary::GetPoints(Before, Data.Selected);
    FVector Moved;
    if (!Data.Selected.Faces.IsEmpty())
    {
        const TOptional<float> Along = LBlockoutDraftsLibrary::FindAlong(Input, Start, PullAxis);
        if (!Along.IsSet())
        {
            return;
        }

        // A face that looks along an axis of the world goes to the grid itself; a slanted one moves in steps of it
        const bool bStraight = LMathLibrary::Abs(Axis.X) > 0.9999f || LMathLibrary::Abs(Axis.Y) > 0.9999f || LMathLibrary::Abs(Axis.Z) > 0.9999f;
        const float From = bStraight ? FVector::DotProduct(Space.TransformPosition(Before.Points[Points[0]]), Axis) : 0.0f;
        Moved = Axis * (LBlockoutDraftsLibrary::Snap(From + *Along, Grid) - From);
        if (LMathLibrary::Abs(*Along) < Grid * 0.5f)
        {
            Moved = FVector();
        }
    }
    else
    {
        // Over the ground, or with Shift up and down
        const FVector Way = Input.bShift ? FVector::Up() : FVector();
        const FVector Grabbed = Space.TransformPosition(Before.Points[Points[0]]);
        FVector Target = Grabbed;
        if (Input.bShift)
        {
            const TOptional<float> Along = LBlockoutDraftsLibrary::FindAlong(Input, Start, Way);
            if (!Along.IsSet())
            {
                return;
            }
            Target.Z = LBlockoutDraftsLibrary::Snap(Grabbed.Z + *Along, Grid);
        }
        else
        {
            FBlockoutGround Ground;
            Ground.Origin = Start;
            const TOptional<FVector2> Beside = LBlockoutDraftsLibrary::FindPlace(Ground, Input, 0.0f);
            if (!Beside.IsSet())
            {
                return;
            }
            Target.X = LBlockoutDraftsLibrary::Snap(Grabbed.X + Beside->X, Grid);
            Target.Y = LBlockoutDraftsLibrary::Snap(Grabbed.Y + Beside->Y, Grid);
            if (Beside->Length() < Grid * 0.5f)
            {
                Target = Grabbed;
            }
        }
        Moved = Target - Grabbed;
    }
    if ((Moved - Offset).Length() < 0.001f)
    {
        return;
    }
    const FVector Local = Space.InverseTransformPosition(Space.Location + Moved);
    FBlockoutSolid Solid = Before;
    if (bExtrude)
    {
        LBlockoutSolidsLibrary::ExtrudeFaces(Solid, Data.Selected.Faces, Local);
    }
    else
    {
        LBlockoutSolidsLibrary::MovePoints(Solid, Points, Local);
        if (TurnsFaces(Before, Solid))
        {
            return;
        }
    }
    if (!bMoved)
    {
        bMoved = true;
        Editor.GetTransactions().Modify(Entity);
    }
    Offset = Moved;
    Entity.EditComponent<CBlockoutMeshComponent>().Solid = MoveTemp(Solid);
}

bool MBlockoutDrag::Finish()
{
    // Back where they were, the new faces along the sides go too
    return !bMoved || Offset.Length() >= 0.001f;
}
