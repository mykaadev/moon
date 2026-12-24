# UI fonts

The UI module puts these fonts into the program. The files of Inter are complete, so that a game can show many languages. The other files hold only the characters that the UI uses.

## Sources and licenses

| File | Source | License |
| --- | --- | --- |
| `Inter-Regular.ttf`, `Inter-SemiBold.ttf` | Inter 4.1, `extras/ttf/` in `Inter-4.1.zip` from <https://github.com/rsms/inter> | SIL Open Font License 1.1, `Inter-OFL.txt` |
| `JetBrainsMono-Regular.ttf` | JetBrains Mono 2.304, `fonts/ttf/` in `JetBrainsMono-2.304.zip` from <https://github.com/JetBrains/JetBrainsMono> | SIL Open Font License 1.1, `JetBrainsMono-OFL.txt` |

| Archive | SHA-256 |
| --- | --- |
| `Inter-4.1.zip` | `9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e` |
| `JetBrainsMono-2.304.zip` | `6f6376c6ed2960ea8a963cd7387ec9d76e3f629125bc33d1fdcd7eb7012f7bbf` |

## Characters

| Font | Characters |
| --- | --- |
| Inter | All characters of the font: Latin, Greek and Cyrillic letters with their accents, and the signs that the UI uses |
| JetBrains Mono | U+0020 to U+007E and U+00A0 to U+00FF. Dashes, quotes, bullet, ellipsis, ‹ ›, € ™, ← ↑ → ↓, minus, ▲ ▼ ▶ ◀, ▴ ▸ ▾, ✓ ✕, ⌘ ⌥ ⇧ and the box drawing characters U+2500 to U+257F. It has no kerning or ligature features |

## Add a character

1. Download the archive of the font, and compare its SHA-256 with the table.
2. Make the new file with `pyftsubset` from fontTools. Keep all name records and the hinting. Inter needs no new file: take it from the archive as it is.
3. Replace the file in this folder.
