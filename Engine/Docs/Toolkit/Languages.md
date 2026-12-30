# Languages

You write your game in your own language. The **Localization** window then shows all its words in one list, and you or a translator write them in other languages beside it.

![The Localization window with all texts of the game, and a new language that has no translations yet](Images/Languages-List.png)

## Add a language

1. Open **Window > Localization**. It finds the words of your game by itself.
2. Click **Add Language**, and pick one.
3. Click its box at the top. The box shows how much of the game is translated.

## Translate

1. Click **Missing** at the top, to see only what is left.
2. Click a text.
3. Write the translation on the right.
4. Press `Ctrl Enter` for the next text that is left.

![The text Moon Crystal with its German translation. The field for a note and the place that uses the text are below it](Images/Languages-Translate.png)

There is nothing to save. On the right you also see:

| Part | What it is for |
| --- | --- |
| **Note for the translator** | What one must know, such as "a button, keep it short". All languages show it |
| **Used in** | Where the text is in the game. The button beside it opens the place |
| **Fits** | Whether the translation has room, and whether the font has all of its letters |

A name in braces, such as `{Count}`, is a place for a value. It must be in the translation too. Click it below the field to put it in.

## See your game in it

At the top right, choose the language in **Preview**. The scene and the game show it at once, also while you play. **Stop Preview** ends it.

Choose **Test language** to find words that nobody can translate. Each text that the editor knows gets accents and becomes longer. A word that looks as before was missed, and a word that does not fit needs more room.

## Why a word is missing from the list

| The word is in | Do this |
| --- | --- |
| A screen from the [Widget Editor](WidgetEditor.md) | Nothing, it is in the list |
| A property of your own component or data file | Mark it with `Localized` |
| Your code | Write it in `MTEXT` |

[Mark a text](../Technical/Localization.md#mark-a-text) shows both.

## When something is wrong

| You see | Do this |
| --- | --- |
| A yellow mark | The original changed after the translation. Correct the translation, or click **Still Right** |
| A red mark | The translation has a mistake, such as a missing `{Count}`. The line below it says what |
| **Fits** says that letters are missing | The font does not have them. Give the widget a font that has them |
| "Open" needs two different words | Give the two texts different categories |

## More

[Localization](../Technical/Localization.md) explains words for one and for many, how players choose their language, and how to work with a translator who has no editor.
