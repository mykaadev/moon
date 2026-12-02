# UI fonts

The UI module compiles these fonts into the program. Each one is a subset of a published font: only the characters that the UI needs.

| File | Source | License |
| --- | --- | --- |
| `Inter-Regular.ttf`, `Inter-SemiBold.ttf` | Inter 4.1, `extras/ttf/` of `Inter-4.1.zip` from github.com/rsms/inter (archive SHA-256 `9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e`) | SIL Open Font License 1.1, `Inter-OFL.txt` |
| `JetBrainsMono-Regular.ttf` | JetBrains Mono 2.304, `fonts/ttf/` of `JetBrainsMono-2.304.zip` from github.com/JetBrains/JetBrainsMono (archive SHA-256 `6f6376c6ed2960ea8a963cd7387ec9d76e3f629125bc33d1fdcd7eb7012f7bbf`) | SIL Open Font License 1.1, `JetBrainsMono-OFL.txt` |
| `LucideIcons.ttf` | Lucide 1.84.0, `lucide.ttf` of `lucide-font-1.84.0.zip` from github.com/lucide-icons/lucide (archive SHA-256 `d577b12b1c2beef76a33361e5d477364efb6809f70b4438cd783e50c340ce21b`) | ISC License, `Lucide-LICENSE.txt` |

## The subsets

Made with fontTools (`pyftsubset` options: keep all name records, keep hinting):

- **Inter:** U+0020–007E, U+00A0–00FF, and the punctuation and symbols the UI writes: dashes, quotes, bullet, ellipsis, ‹ › arrows, ↺, minus, ×, ▲▼▶◀▸▾, ✓, ✕, ⌘ ⌥ ⇧. Kerning and ligature features kept.
- **JetBrains Mono:** the same characters plus box drawing (U+2500–257F), for trees in text.
- **Lucide:** only the icons named in `EUIIcon`. The layout tables (GSUB, GPOS, GDEF) are removed from the source font first, since its ligature table stops the subsetter, and icons need none.

To add a character or an icon, make a new subset from the source archive with the same options and the longer list, replace the file, and update `EUIIcon` for icons.
