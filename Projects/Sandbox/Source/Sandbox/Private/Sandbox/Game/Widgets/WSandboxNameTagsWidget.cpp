#include "Sandbox/Game/Widgets/WSandboxNameTagsWidget.h"

#include "Rendering/Types/FCameraView.h"
#include "Sandbox/Behaviors/BNameTagLoadBehavior.h"
#include "Sandbox/Behaviors/BStressGridBehavior.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Types/FUIStyle.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

WSandboxNameTagsWidget::WSandboxNameTagsWidget(const MUIContext& InUI)
    : UI(InUI)
{
}

void WSandboxNameTagsWidget::Gather(MWorld& World)
{
    // The copies move in fixed steps and have no parent, so their own place is where they stand
    Tags.Clear();
    World.Each<CBehaviorListComponent>([this](FEntity Entity, const CBehaviorListComponent&)
    {
        const BNameTagLoadBehavior* const Load = Entity.FindBehavior<BNameTagLoadBehavior>();
        const BStressGridBehavior* const Grid = Load ? Entity.FindBehavior<BStressGridBehavior>() : nullptr;
        if (Grid == nullptr)
        {
            return;
        }
        const TArrayView<const FEntity> Copies = Grid->GetCopies();
        for (const int32 Index : Load->GetTagged())
        {
            const CTransformComponent* const Transform = Copies.IsValidIndex(Index) ? Copies[Index].FindComponent<CTransformComponent>() : nullptr;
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

void WSandboxNameTagsWidget::Draw(const WUICanvasWidget& Canvas, const FCameraView& View) const
{
    ENGINE_TRACE_SCOPE("Sandbox.NameTags");
    const FUIColors& Colors = UI.GetStyle().Colors;
    const FUIFont Font = UI.GetToolFont(EUIFont::Small);
    const FVector2 Picture = Canvas.GetSize();
    // The grids' rows run away from the camera, so the tags are drawn from the last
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
