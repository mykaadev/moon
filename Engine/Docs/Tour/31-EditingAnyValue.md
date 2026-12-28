# Editing any value

<!-- route {"id": "values", "family": "editor"} -->

*From a type that the editor does not know to its fields.*

Details can edit a type that was written after the editor. There is no field code for each type: a type becomes a list of described properties, and the grid knows how to edit sixteen sorts of property. Everything else is made of those.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## [The Details panel](04-Behaviors.md#the-details-panel)

<!-- stop {"id": "details-blocks"} -->

## [MPROPERTY and reflection](04-Behaviors.md#mproperty-and-reflection)

<!-- stop {"id": "describe"} -->

## A type becomes a description

<!-- stop {"id": "values-describe", "file": "Engine/Source/Engine/Core/Public/Core/Reflection/Libraries/LReflectionLibrary.h", "from": "void LReflectionLibrary::DescribeValue(FPropertyInfo& Property)", "to": null, "mark": ["TPropertyType<ValueType>::Type", "std::is_enum_v<ValueType>", "IsList<ValueType>()", "&GetStruct<ValueType>()"], "checked": "0136d1e5b8c5"} -->

The compiler makes this choice for the type of each property. It is a simple value, an enum, a list, or a struct that has properties of its own. What the editor needs later, such as how to copy or to compare the value, is kept as a pointer to a function.

After this, the editor does not need the C++ type. It works with an address and this description, and that is why it can edit a type that it never saw.

[`Engine/Source/Engine/Core/Public/Core/Reflection/Libraries/LReflectionLibrary.h`](../../Source/Engine/Core/Public/Core/Reflection/Libraries/LReflectionLibrary.h)

## [Drawing the properties](13-Undo.md#drawing-the-properties)

<!-- stop {"id": "details-draw"} -->

## From properties to rows

<!-- stop {"id": "values-rows", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.cpp", "from": "void LPropertiesStepsLibrary::AddRows(", "to": null, "mark": ["Categories.AddUnique", "IsConditionShown(", "Header.Type = EPropertyRow::Category;", "AddPropertyRows("], "checked": "11e99e472e3e"} -->

Before anything is drawn, the object becomes a flat list of rows. The rows are data, so a test can check them without a window. The same function runs again for a struct inside a struct.

A header is added only when its first property shows. So a category is never empty, whatever the search and the conditions hide.

A value marked `Advanced` waits behind a row such as "2 More" until someone changes it. A struct that says no more than its category adds its values without a row of its own.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.cpp)

## A value of any type of a kind

<!-- stop {"id": "values-any", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.cpp", "from": "void LPropertiesStepsLibrary::AddAnyRows(", "to": null, "mark": ["Value.GetProblem()", "FString(\"Kept as Text\")", "Value.GetStruct()", "AddRows(Rows, InnerId"], "checked": "77e47840338b"} -->

A property can hold one of many types, such as a shape that is a box or a cone. The row shows a menu with the types that are registered, and the properties of the picked one follow below it. If you pick another type, the properties that both have keep their values.

If the file names a type that no linked module has, its text is not lost. It shows as a row that you cannot change, and saving writes it back.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.cpp)

## Drawing the rows

<!-- stop {"id": "values-draw", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Widgets/WPropertyGridWidget.cpp", "from": "bool WPropertyGridWidget::Draw(", "to": null, "mark": ["LPropertiesLibrary::BuildRows(", "LUILibrary::IsRowVisible()", "DrawRow(Row, Shown, OnBeforeEdit)"], "checked": "cd31e4173342"} -->

The rows are made again in each frame, so the grid never shows an old value. A row out of view takes its place but draws nothing, so a long list costs little. A curve is always drawn, because its row is taller than the others, and so is a struct that has a field of its own. While a menu is open, all rows are drawn, so the row of the menu cannot vanish.

A row holds the address of its value. When a list gets longer its elements can move in memory, and the addresses of the later rows are wrong. The grid then makes all rows again before it goes on.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Widgets/WPropertyGridWidget.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Properties/Widgets/WPropertyGridWidget.cpp)

## Hints instead of code

<!-- stop {"id": "values-hints", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Widgets/WPropertyGridWidget.cpp", "from": "bool WPropertyGridWidget::DrawFloat(", "to": null, "mark": ["Property.Units", "ClampMin.IsSet() && Property.ClampMax.IsSet()", "LUILibrary::SliderFloat(", "LPropertiesLibrary::Write("], "checked": "29a173bdb321"} -->

The words in MPROPERTY choose the field. A number with a lowest and a highest value is a slider with the number beside it. Without one of them it is a number that you drag. The unit is written after it where there is room.

The field changes a copy. The real value changes only in Write, after the owner of the grid had the chance to keep the old one.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Widgets/WPropertyGridWidget.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Properties/Widgets/WPropertyGridWidget.cpp)

## Writing a value

<!-- stop {"id": "values-write", "file": "Engine/Source/Editor/EditorFramework/Public/EditorFramework/Properties/Libraries/LPropertiesLibrary.h", "from": "static void Write(const FPropertyRowView& Row, ValueType&& Edited", "to": 8, "mark": ["OnBeforeEdit(FPropertyEdit(Row.Path));", "Row.Value) ="], "checked": "9643aa1d98b8"} -->

Before the new value goes in, the grid tells its owner which property is about to change. The old value is still there at that moment, so the undo step can keep it. The grid itself knows nothing about undo. The buttons of a list and the menu of a type tell the owner in the same way.

[`Engine/Source/Editor/EditorFramework/Public/EditorFramework/Properties/Libraries/LPropertiesLibrary.h`](../../Source/Editor/EditorFramework/Public/EditorFramework/Properties/Libraries/LPropertiesLibrary.h)

## [Before a value changes](13-Undo.md#before-a-value-changes)

<!-- stop {"id": "edit-hook"} -->

## Lists of unknown things

<!-- stop {"id": "values-lists", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesLibrary.cpp", "from": "bool LPropertiesLibrary::DuplicateElement(", "to": null, "mark": ["List.SetNum(", "LReflectionLibrary::Copy(", "List.MoveElement("], "checked": "b075e1d5b658"} -->

This is Duplicate in the menu of an element. The code does not know the type of the elements. The description of the list has functions that count, resize and move, and the description of the element knows how to copy.

So it adds an element at the end, copies into it and moves it to its place. It asks for both addresses after the list grew, because the elements can lie elsewhere then.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesLibrary.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Properties/Libraries/LPropertiesLibrary.cpp)

## Your own type

<!-- stop {"id": "values-own", "file": "Engine/Source/Features/Blockout/Public/Blockout/Types/BlockoutForms.h", "from": "struct MSTRUCT(DisplayName(\"Stairs\")", "to": null, "mark": ["MSTRUCT(DisplayName(\"Stairs\")", "MPROPERTY(EditAnywhere, ClampMin(1.0f)", "float StepHeight = 20.0f;"], "checked": "6ddb2ce77c2d"} -->

A type gets its editor from its header. Mark the struct with MSTRUCT and each value with MPROPERTY, and write the limits, the unit and the tooltip as hints. The stairs of Blockout have no other field code.

Your struct can now be a property of a component, an element of a list, or part of another struct. You cannot register a field that you draw yourself. If a whole asset needs a view of its own, it gets an [asset editor](05-AssetsAndTheirEditors.md#your-own-asset-editor). [Properties](../Technical/Reflection.md#specifiers) lists all hints.

[`Engine/Source/Features/Blockout/Public/Blockout/Types/BlockoutForms.h`](../../Source/Features/Blockout/Public/Blockout/Types/BlockoutForms.h)

## Your own type in the menu

<!-- stop {"id": "values-own-kind", "file": "Engine/Source/Features/Blockout/Private/MBlockoutModule.cpp", "from": "class MBlockoutModule final", "to": null, "mark": ["GetRegistry<MKindRegistry>()", "Kinds.Register<FBlockoutForm, FBlockoutStairs>(\"Stairs\")"], "checked": "63f128958714"} -->

If your type derives from a kind that exists, one line in the Register of your module puts it into every menu of that kind. The name in quotes is what files store. If you change it later, give the old name too, as in `("Steps", {"Stairs"})`, or the files that hold it do not load the value.

[Properties](../Technical/Reflection.md#hold-a-value-of-any-type-of-a-kind) shows how to make a kind of your own.

[`Engine/Source/Features/Blockout/Private/MBlockoutModule.cpp`](../../Source/Features/Blockout/Private/MBlockoutModule.cpp)
