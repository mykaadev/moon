# Localization

Localization shows the words of your game in the language of the player. You write each text one time, in your own language. The editor finds the texts, translators write them in other languages, and the game shows the right one.

![The Localization window: the languages with their progress, the texts of the game with their translations, and the text that is being translated](Images/Editor-Localization.png)

## Concepts

| Term | Meaning |
| --- | --- |
| Source text | The words as you wrote them in the project |
| Source language | The language of the source texts. English, unless you change `text.SourceLanguage` |
| Translation | The words of one text in one other language |
| Category | A group of texts, such as `Items.Names`. A dot makes a group in a group |
| Placeholder | A name in braces, such as `{Count}`. The game puts a value there |
| Language file | An asset with the translations of one language |

## Mark a text

Languages can translate only the texts that the editor finds:

| The words are in | Do this |
| --- | --- |
| A text or a button of a [screen](GameUI.md) | Nothing. Their category is **Category** in the **Screen** section of the widget editor, or else the name of the file |
| A property | Mark it with `Localized` |
| Code | Write them in `MTEXT` |

### In a property

`Localized` works on an `FString` and on a `TArray<FString>`, and needs a category:

```cpp
MPROPERTY(EditAnywhere, Localized("Items.Names"))
FString Title;
```

The same words in the same category are one text, with one translation. If one word needs two translations, such as "Open" on a door and "Open" on a shop, use two categories.

### In code

`MTEXT` takes a key and the source text. The part of the key before the last dot is the category:

```cpp
const FText Paused = MTEXT("Hud.Paused", "Paused");
const FText Found = MTEXT("Hud.CoinsFound", "Coins found: {Count}").With("Count", CoinCount);
```

`FText` and `MTEXT` need no include. Write the key and the words as literals in quotes, because the editor reads them from your source files. Give each text a key of its own.

Do not put a sentence together from parts, such as `"Coins: " + Count`. The order of the words is different in other languages. Use a placeholder.

## Show a text in the game

A widget needs no code: it shows its words, and a `Localized` property of a component, in the language of the player.

To give a widget a text from code, use `LocalizedTexts` in place of `Texts`. This example fills `{Hint}` in a screen:

```cpp
#include "GameUI/Types/GameUITypes.h"

FWidgetBindings Bindings;
Bindings.LocalizedTexts.Add("Hint", MTEXT("Hud.Jump", "Press {Key} to jump").With("Key", "Space"));
```

For words that you draw yourself, ask `SLocalizationSubsystem`. Add `"Localization"` to the `Dependencies` of your module:

```cpp
#include "Localization/Subsystems/SLocalizationSubsystem.h"

const SLocalizationSubsystem& Localization = Application.GetSubsystem<SLocalizationSubsystem>();
const FString Words = Localization.GetText(MTEXT("Hud.Paused", "Paused"));
```

In a behavior, `GetWorld().FindSubsystem<SLocalizationSubsystem>()` gives a pointer to it.

Keep the `FText`, not the words. If you keep the words for more than one frame, make them again when `Localization.GetRevision()` changes.

A value can be a text too. For the words of a `Localized` property, use `FText::FromSource` with the same category:

```cpp
const FText Took = MTEXT("Hud.Took", "You took {Item}").With("Item", FText::FromSource(Item.Title, "Items.Names"));
```

## Plurals and gender

A choice is a placeholder with options. The value selects one of them:

```cpp
const FText Coins = MTEXT("Hud.Coins", "{Count} {Count|one:coin|other:coins}").With("Count", CoinCount);
```

It works the same in a widget: `{Coins} {Coins|one:coin|other:coins}`.

The game looks for an option in this order:

1. The option with exactly the value as its name, such as `0:no coins`.
2. The plural group of the number: `zero`, `one`, `two`, `few`, `many` or `other`.
3. `other`. Each choice needs it.

Each language has its own groups. English has `one` and `other`, Russian also has `few` and `many`, and Japanese has only `other`. A translator writes the groups of the translation, so your code stays the same.

For gender, give the value a form. The words show the value, and the form selects the option:

```cpp
const FText Ready = MTEXT("Hud.Ready", "{Name} is ready").With("Name", PlayerName, bFemale ? "female" : "male");
```

A translation can have a choice that the source text does not have. English needs none here, and French does:

```text
{Name} {Name|female:est prête|other:est prêt}
```

## Translate

### Add a language

1. Open **Window > Localization**. It finds the texts of your game by itself.
2. Select **Add Language**, and pick a language. For one that is not in the list, write its code and its name.
3. Click a bar in **Overview** to see the texts that are left, and write the translations. They are saved by themselves.

Each language is a file, such as `Content/Languages/French.asset`. The game finds it there, and a zip of the game has it too.

### See what is left

| Color | State | Meaning |
| --- | --- | --- |
| Green | Translated | Players see the translation |
| Yellow | Changed | The source text changed after the translation. Players see the source text until you correct the translation or select **Still Right** |
| Red | Wrong | The translation has a mistake, such as a placeholder that is not in it. The line below it says what. Players see it as it is |
| Gray | Missing | There is no translation. Players see the source text |

In the list, a triangle marks the yellow ones and a circle with a line the red ones. The number on the tab is how many texts are left in the language that you look at.

### Work in the window

| To | Do this |
| --- | --- |
| Put in a placeholder such as `{Count}` | Click it below the translation |
| Use another word for one and for many | Click the placeholder with `one:` and `other:`, and write a word after each colon. **In the game** shows how it reads with different numbers |
| Tell the translators something | Write it in **Note for the translator**. Every language shows it |
| See where a text is | Use the buttons in **Used in**. For another scene, stop playing first |
| See whether it fits | Look at **Fits**. It has the width of each widget that has a size of its own, and the letters that a font of the game does not have |
| Remove translations that nothing uses | Select **Not used** below the categories. They stay until you remove them |

**Next** or `Ctrl Enter` goes to the next text that is left. The [Editor](Editor.md#keyboard-shortcuts) page has the other shortcuts.

### See the game in a language

Select a language in **Preview**. The scene and the game show it, also while the game plays. This changes no setting. While it is on, a language that you pick in the options menu of the game does not show. **Stop Preview** ends it.

### Find texts that nobody can translate

Select **Test language** in **Preview**. It needs no translations: it puts accents on the letters of each text, makes the text longer, and puts it in brackets. `Open` becomes `[Öpéñ åé]`.

| You see | Do this |
| --- | --- |
| Words without accents | [Mark the text](#mark-a-text) |
| Words that do not fit | Give the widget more room, because many languages need more than English |

### Work with a translator

Send the language file. It is text, and the [reference](#language-file) shows its form. When you get it back, copy it over the old one: the window joins it with your changes. If both of you changed the same text, yours stays, and `Ctrl Z` gives the other one.

The file has only the texts with a translation or a note. To send a list of the texts that are left, use [`text.check`](#check-the-translations-in-an-automated-build).

## Let the player pick a language

At the first start, the game uses the language of the system, if the project has it. If not, it uses the source language.

Put the languages in your options menu. `GetLanguages` gives each one that the project has, with its `Code` and its `Name` in its own words, such as `Français`. This button goes to the next one:

```cpp
#include "Application/Objects/MApplication.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"

void MMyGame::NextLanguage(MApplication& Application)
{
    const SLocalizationSubsystem& Localization = Application.GetSubsystem<SLocalizationSubsystem>();
    const TArray<FLanguageInfo>& Languages = Localization.GetLanguages();
    const int32 Index = Languages.IndexOfByPredicate([&Localization](const FLanguageInfo& Language)
    {
        return Language.Code == Localization.GetLanguage();
    });
    const FString Next = Languages[(Index + 1) % Languages.Num()].Code;
    Application.SetUserSetting("text.Language", Next);
}
```

All widgets change at once. The game keeps only the code of the language, in the [options of the player](SettingsAndConsole.md#which-value-wins). Scenes and [save games](SaveGames.md) never hold a translation: a `Localized` property always has the source text.

To go back to the language of the system, remove the choice of the player:

```cpp
const TResult<void> Reset = Application.ResetSetting("text.Language", ESettingLayer::User);
if (Reset.IsError())
{
    LLogLibrary::Error(LogGame, "{}", Reset.GetError().Message);
}
```

## Check the translations in an automated build

```sh
Binaries/Development/MyGameCLI "text.check --strict"
```

The command lists each translation that is missing, changed or wrong, with the place of its text. With `--strict`, its exit code is `1` if there is one. Without it, the command only lists them. Refer to [Command Line](CommandLine.md) for its inputs.

An automated run of the game uses the source language, unless `Config/Project.ini` sets another one, so a test does not depend on the computer. To run it in another language, add `-text.Language=fr`.

## Reference

### Settings

| Setting | Meaning |
| --- | --- |
| `text.Language` | The code of the language that players see. Empty is the language of the system. `test` is the test language |
| `text.SourceLanguage` | The code of the language that your source texts are in |

Both are in **Edit > Settings > Localization**. If the project does not have the language, the log has a warning and players see the source texts.

A code is `fr`, or `pt-BR` for a language of one region. `pt-BR` takes a text that it does not have from `pt`, and then from the source text.

### Language file

A `.language` file that you put in `Content` becomes a `.asset` file, and its text goes below the `#~ data` line:

```toml
[Language]
Code = "fr"
Name = "Français"

[Texts."Hud.CoinsFound"]
Source = "Coins found: {Count}"
Text = "Pièces trouvées : {Count}"
Note = "Shows for two seconds"
```

| Key | Meaning |
| --- | --- |
| `Code`, `Name` | The language, and its name in its own words |
| `[Texts."Hud.CoinsFound"]` | The key of the text. A text of a property or a widget has its category and a number that the window makes |
| `Source` | The source text that the translation is for. If it is different from the one in the project, the translation is Changed |
| `Text` | The translation |
| `Place` | Where the text was. Only for people |
| `Note` | A note for the translator |

The file of the source language holds the notes and the name of that language. The game does not read translations from it, so correct a source text where you wrote it.

## Debug

- If a text stays in the source language, look for it in the window. If it is not there, it is not marked. If it is yellow, correct it.
- If a text shows `{Count}`, no value has that name. Look at the spelling in `With` or in the bindings.
- If the window names a problem in **To look at in the texts**, a text or a file cannot be read, or two different texts have one key.
- If letters show as `?` or as boxes, the font of the style does not have them. Select another font in the [style](GameUI.md#style-keys).

## Limits

- An `FText` cannot be a property or go in a save game. Use an `FString` with `Localized`.
- `With` writes a number with a decimal point in each language. To show it differently, give the finished text. A choice does not see a number in a text such as `1,200`, and takes `other`.
- Braces always mark a placeholder. To show a brace, put it in as a value. An option cannot hold a placeholder or a `|`.
- A widget does not break a long text into lines or make it smaller.
- Text goes from left to right, and letters do not join. Arabic and Hebrew do not show correctly.
- The font of the tools has Latin, Greek and Cyrillic letters. For others, such as Japanese, your styles need a font that has them.
- Pictures, sounds and the names of keys stay the same in each language.
- The editor itself is in English.

## Source

| Type | Responsibility |
| --- | --- |
| `FText`, `MTEXT` | A text for players: its key, its source text and its values |
| `LTextFormatLibrary`, `LPluralRulesLibrary` | Put the values in, and select the options of a choice |
| `SLocalizationSubsystem` | Loads the language of the player, and gives the words of a text |
| `LLanguageFileLibrary` | Reads and writes a language file |
| `LTestLanguageLibrary` | Makes the words of the test language |
| `MProjectTextSearch` | Finds the texts of a project |

`FText` and its helpers are in `Engine/Source/Engine/Core`, in `Strings`, and the search is in `Engine/Source/Editor/Authoring`. The rest is in `Engine/Source/Features/Localization`. The window is in `Engine/Source/Editor/LocalizationEditor`.
