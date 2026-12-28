#include "EffectEditor/Objects/MEffectEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EffectEditor/Libraries/LEffectEditorLibrary.h"
#include "EffectEditor/Widgets/WEffectEditorWidget.h"
#include "EffectEditor/Widgets/WEffectModulesWidget.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

MEffectEditor::MEffectEditor(IEditorContext& InEditor, FAssetId Asset)
    : MFileAssetEditor(InEditor, Data, Asset, "Effect"), Editor(InEditor)
{
    Read();
}

TResult<void> MEffectEditor::ReadText(const FString& Text)
{
    FEffect Effect;
    ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(LReflectionLibrary::GetStruct<FEffect>(), &Effect, Text, "The file"));
    Data.Effect = MoveTemp(Effect);
    Data.bStale = true;
    return {};
}

TResult<FString> MEffectEditor::WriteText(const FString& Before)
{
    return LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FEffect>(), &Data.Effect, Before);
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

void MEffectEditor::DrawFile(FVector2 Size)
{
    LEffectEditorLibrary::Update(Data, Editor);
    WEffectEditorWidget::Draw(Data, Editor, Size);
}

void MEffectEditor::DrawFileFields(WAssetFieldsWidget& Fields)
{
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
