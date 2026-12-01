#include "DetailsPanel.h"

#include "Application/Application.h"
#include "Editor.h"
#include "UI/UI.h"
#include "UI/UIContext.h"
#include "World/Components.h"

// The id of the Details panel
static constexpr FStringView DetailsPanelId = "Level.Details";

SDetailsPanel::SDetailsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SDetailsPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(DetailsPanelId),
        .Title = "Details",
        .Group = "Level",
        .Icon = EUIIcon::Settings,
        .DefaultDock = EUIDock::RightBottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SDetailsPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(DetailsPanelId);
}

void SDetailsPanel::Draw()
{
    const FEntity Entity = Editor.GetSelection();
    if (!Entity.IsValid())
    {
        SUI::TextWrapped("Select an entity in the Outliner or the viewport.", EUITone::Faint);
        return;
    }

    // The name, and which entity of which world this is
    FString Name(Entity.GetName());
    if (SUI::TextField("Name", Name, "Name"))
    {
        Entity.Get<FNameComponent>().Name = Name;
    }
    const FStringView WorldName = Editor.IsPlaying() ? "play world" : "edit world";
    const FEntity Parent = Entity.GetParent();
    SUI::TextInFont(Parent.IsValid() ? FString::Format("Child of {} \xC2\xB7 {}", Parent.GetName(), WorldName) : FString(WorldName), EUIFont::Small, EUITone::Faint);

    if (FTransformComponent* const Transform = Entity.Find<FTransformComponent>())
    {
        SUI::SectionLabel("Transform");
        if (SUI::BeginProperties("Transform"))
        {
            bool bChanged = DrawVector("Location", Transform->Local.Location, 1.0f, "cm");
            const FRotator Rotator = Transform->Local.Rotation.ToRotator();
            // Adding zero turns a negative zero into a plain one, so no "-0.00" shows
            FVector Angles{Rotator.Roll + 0.0f, Rotator.Pitch + 0.0f, Rotator.Yaw + 0.0f};
            if (DrawVector("Rotation", Angles, 0.5f, "\xC2\xB0"))
            {
                Transform->Local.Rotation = FRotator{.Pitch = Angles.Y, .Yaw = Angles.Z, .Roll = Angles.X}.ToQuat();
                bChanged = true;
            }
            bChanged = DrawVector("Scale", Transform->Local.Scale, 0.01f, "") || bChanged;
            SUI::EndProperties();

            // A moved entity jumps to its new place instead of sliding there
            if (bChanged)
            {
                Transform->bTeleport = true;
            }
        }
    }

    // The components, by name, until reflection can show their values
    SUI::SectionLabel("Components");
    for (const FString& Component : Editor.GetShownWorld().GetComponentNames(Entity))
    {
        SUI::TextMono(Component, EUITone::Muted);
    }

    SUI::Space(6.0f);
    if (SUI::Button("Delete Entity", EUIButton::Danger, EUIIcon::Delete))
    {
        Editor.DestroySelection();
    }
    SUI::Tooltip("Destroys the entity and its children");
}

bool SDetailsPanel::DrawVector(FStringView Label, FVector& Value, float Speed, FStringView Unit)
{
    SUI::Property(Label);
    const float Spacing = SUI::GetItemSpacing().X;
    const float Width = (SUI::GetAvailableSize().X - Spacing * 2.0f) / 3.0f;
    float* const Parts[] = {&Value.X, &Value.Y, &Value.Z};
    bool bChanged = false;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine();
        }
        SUI::SetNextWidth(Width);
        bChanged = SUI::DragFloat(FString::Format("{}.{}", Label, Index), *Parts[Index], {.Speed = Speed, .Unit = Unit, .Decimals = 2}) || bChanged;
    }
    return bChanged;
}
