# UI fonts

The UI module puts these fonts into the program. The files of Inter are complete, so that a game can show many languages. The other files hold only the characters that the UI uses.

## Sources and licenses

| File | Source | License |
| --- | --- | --- |
| `Inter-Regular.ttf`, `Inter-SemiBold.ttf` | Inter 4.1, `extras/ttf/` in `Inter-4.1.zip` from <https://github.com/rsms/inter> | SIL Open Font License 1.1, `Inter-OFL.txt` |
| `JetBrainsMono-Regular.ttf` | JetBrains Mono 2.304, `fonts/ttf/` in `JetBrainsMono-2.304.zip` from <https://github.com/JetBrains/JetBrainsMono> | SIL Open Font License 1.1, `JetBrainsMono-OFL.txt` |
| `LucideIcons.ttf` | Lucide 1.84.0, `lucide.ttf` in `lucide-font-1.84.0.zip` from <https://github.com/lucide-icons/lucide> | ISC License, `Lucide-LICENSE.txt` |

| Archive | SHA-256 |
| --- | --- |
| `Inter-4.1.zip` | `9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e` |
| `JetBrainsMono-2.304.zip` | `6f6376c6ed2960ea8a963cd7387ec9d76e3f629125bc33d1fdcd7eb7012f7bbf` |
| `lucide-font-1.84.0.zip` | `d577b12b1c2beef76a33361e5d477364efb6809f70b4438cd783e50c340ce21b` |

## Characters

| Font | Characters |
| --- | --- |
| Inter | All characters of the font: Latin, Greek and Cyrillic letters with their accents, and the signs that the UI uses |
| JetBrains Mono | U+0020 to U+007E and U+00A0 to U+00FF. Dashes, quotes, bullet, ellipsis, ‹ ›, € ™, ← ↑ → ↓, minus, ▲ ▼ ▶ ◀, ▴ ▸ ▾, ✓ ✕, ⌘ ⌥ ⇧ and the box drawing characters U+2500 to U+257F. It has no kerning or ligature features |
| Lucide | The icons with a name in `EUIIcon`. `ChevronLeft` is `ChevronRight` mirrored in the file, and `ChevronUp` is `ChevronDown` mirrored |

## Add a character or an icon

1. Download the archive of the font, and compare its SHA-256 with the table.
2. For Lucide, remove the tables GSUB, GPOS and GDEF from the font. The ligature table stops `pyftsubset`.
3. Make the new file with `pyftsubset` from fontTools. Keep all name records and the hinting. Inter needs no new file: take it from the archive as it is.
4. Replace the file in this folder.
5. For an icon, add its Lucide name to `EUIIcon` in `Core/Public/Style/StyleNames.h`, and its character to `IconGlyphs` in `FUIStyles` at the same place in the list.
