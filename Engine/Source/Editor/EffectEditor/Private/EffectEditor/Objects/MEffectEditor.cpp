#include "EffectEditor/Objects/MEffectEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EffectEditor/Libraries/LEffectEditorLibrary.h"
#include "EffectEditor/Widgets/WEffectEditorWidget.h"
#include "EffectEditor/Widgets/WEffectModulesWidget.h"

MEffectEditor::MEffectEditor(IEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LEffectEditorLibrary::Read(Data, Editor);
}

void MEffectEditor::Read()
{
    LEffectEditorLibrary::Read(Data, Editor);
}

TResult<FString> MEffectEditor::Save()
{
    return LEffectEditorLibrary::Save(Data, Editor);
}

TResult<FString> MEffectEditor::Play()
{
    LEffectEditorLibrary::Restart(Data);
    Data.bPlaying = true;
    return FString("Plays the effect.");
}

TResult<void> MEffectEditor::Select(FStringView Name)
{
    const int32 Found = Data.Effect.Emitters.IndexOfByPredicate([Name](const FParticleEmitter& Emitter) { return Emitter.Name == Name; });
    if (Found == IndexNone)
    {
        return MakeError("The effect has no emitter named \"{}\".", Name);
    }
    Data.Emitter = Found;
    return {};
}

void MEffectEditor::DrawView(FVector2 Size)
{
    LEffectEditorLibrary::Update(Data, Editor);
    WEffectEditorWidget::Draw(Data, Editor, Size);
}

void MEffectEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    FPropertyGridContext Context = Editor.MakeGridContext();
    Context.WholeStruct = &LReflectionLibrary::GetStruct<FEffect>();
    Context.Whole = &Data.Effect;
    WEffectModulesWidget::Draw(Data, Editor, Fields, Context);
    Context.HiddenProperties.Add("Emitters");
    if (Fields.Draw("Effect", LReflectionLibrary::GetStruct<FEffect>(), &Data.Effect, Context))
    {
        LEffectEditorLibrary::MarkChanged(Data);
    }
}

void MEffectEditor::Render(MRenderer& Renderer)
{
    if (Data.Scene.IsValid())
    {
        Data.Scene->Render(Renderer);
    }
}
