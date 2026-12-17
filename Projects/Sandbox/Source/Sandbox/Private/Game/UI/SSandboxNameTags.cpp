#include "Game/UI/SSandboxNameTags.h"

#include "Behaviors/MNameTagLoad.h"
#include "Behaviors/MStressGrid.h"
#include "Components/Data/Components.h"
#include "Rendering/FCameraView.h"
#include "UI/Data/FUIStyle.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUICanvas.h"
#include "World/MWorld.h"

SSandboxNameTags::SSandboxNameTags(const MUIContext& InUI)
    : UI(InUI)
{
}

void SSandboxNameTags::Gather(MWorld& World)
{
    // The copies move in fixed steps, which have run by now, and have no parent, so their own
    // place is where they stand this frame; only the copies that carry a tag are visited
    Tags.Clear();
    World.Each<FBehaviorListComponent>([this](MEntity Entity, const FBehaviorListComponent&)
    {
        const MNameTagLoad* const Load = Entity.FindBehavior<MNameTagLoad>();
        const MStressGrid* const Grid = Load ? Entity.FindBehavior<MStressGrid>() : nullptr;
        if (Grid == nullptr)
        {
            return;
        }
        const TArrayView<const MEntity> Copies = Grid->GetCopies();
        for (const int32 Index : Load->GetTagged())
        {
            const FTransformComponent* const Transform = Copies.IsValidIndex(Index) ? Copies[Index].FindComponent<FTransformComponent>() : nullptr;
            if (Transform != nullptr)
            {
                FTag Tag;
                Tag.Location = Transform->Local.Location + FVector(0.0f, 0.0f, Height);
                Tag.Number = Index;
                Tag.Fill = Load->GetTagFill(Index);
                Tags.Add(Tag);
            }
        }
    });
}

void SSandboxNameTags::Draw(const SUICanvas& Canvas, const FCameraView& View) const
{
    ENGINE_TRACE_SCOPE("Sandbox.NameTags");
    const FUIColors& Colors = UI.GetStyle().Colors;
    const FUIFont Font = UI.GetToolFont(EUIFont::Small);
    const FVector2 Picture = Canvas.GetSize();
    // The grids' rows run away from the camera, so the tags are drawn from the last, and the near ones cover the far
    for (int32 Index = Tags.Num() - 1; Index >= 0; --Index)
    {
        const FTag& Tag = Tags[Index];
        // A tag shows when it is in front of the camera, near enough and on the picture
        const FCameraPoint Point = View.Project(Tag.Location, Picture);
        const FVector2 Corner = Point.Screen - FVector2(TagSize.X * 0.5f, TagSize.Y);
        const bool bOnPicture = Corner.X > -TagSize.X && Corner.Y > -TagSize.Y && Corner.X < Picture.X && Corner.Y < Picture.Y;
        if (Point.Depth <= 0.0f || Point.Depth > MaxDistance || !bOnPicture)
        {
            continue;
        }
        Canvas.FillRect(Corner, Corner + TagSize, Colors.Panel);
        const FString Text = FString::Format("Copy {} {}%", Tag.Number, static_cast<int32>(Tag.Fill * 100.0f));
        Canvas.Text(Font, TextSize, Corner + FVector2(Padding, Padding), Text, Colors.Text);
        const FVector2 BarCorner = Corner + FVector2(Padding, TagSize.Y - Padding - BarHeight);
        const float BarWidth = TagSize.X - Padding * 2.0f;
        Canvas.FillRect(BarCorner, BarCorner + FVector2(BarWidth, BarHeight), Colors.Field);
        Canvas.FillRect(BarCorner, BarCorner + FVector2(BarWidth * Tag.Fill, BarHeight), Colors.Accent);
    }
}
