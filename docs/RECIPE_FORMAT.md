# JIGGER2 recipe pack format

Version 2 of the wire format Jigger uses to move recipe packs between
the phone (PebbleKit JS) and the watch (C). It is line-oriented and
dependency-free on purpose: the watch parses it without a JSON library
and with a tiny stack footprint. Version 1 packs (`JIGGER1`) are still
accepted by the parser; the watch re-syncs from the phone once after an
upgrade so stored packs move to version 2 automatically.

## Grammar

```
pack        := magic newline line*
magic       := "JIGGER1" | "JIGGER2"
line        := blank | recipe | ingredient | step | category_mod | favorite_mod
blank       := (space | tab | CR)* LF
category_mod       := "!" space? category LF
favorite_mod       := "*" LF
recipe      := "#" space? name LF
ingredient  := "@" space? text LF
step        := ">" space? text LF
```

- The first non-blank line must be `JIGGER1` or `JIGGER2`.
- `!` sets the **category** of the recipe introduced by the next `#` line
  (last one wins; a second `!` replaces the first).
- `*` marks the recipe introduced by the next `#` line as a **favorite**.
- Modifiers survive blank lines but are consumed by the next `#` line;
  a pending modifier followed by any other line type (other than another
  modifier or a blank line) is a parse error.
- `#` starts a recipe; the rest of the line is its name.
- `@` adds an ingredient to the current recipe.
- `>` adds an instruction step to the current recipe.
- Ingredients/steps before the first `#` are an error.
- Values may contain `#`, `@`, `>`, `!`, `*` (only the first character of
  a line is the marker). Values must not contain newlines.
- A single trailing CR per line is tolerated (CRLF input).
- The final line may omit its newline.

## Limits

| Field      | Max bytes (UTF-8) |
|------------|-------------------|
| name       | 40                |
| category   | 24                |
| ingredient | 64                |
| step       | 140               |

These mirror `PACK_NAME_MAX` / `PACK_CATEGORY_MAX` /
`PACK_INGREDIENT_MAX` / `PACK_STEP_MAX` in `src/c/pack.h` and `LIMITS`
in `src/pkjs/pack.js`; the node test suite fails if the two drift apart.
The serializer splits over-long text at word boundaries (hard-splitting
single long words) so no information is lost; the parser rejects
over-long values as corrupt.

Counts: at most 64 recipes and 8192 bytes per pack (both sides
enforce; the watch refuses larger packs).

## Example

```
JIGGER2
! Classics
*
# Old Fashioned
@ 2 oz bourbon
@ 1 sugar cube
@ 2 dashes Angostura bitters
@ 1 splash of water
> Muddle the sugar with the bitters and water until mostly dissolved.
> Add the bourbon and one large ice cube. Stir for 20 seconds.
> Strain over a large cube, or serve straight up. Garnish with orange peel.
! Long Drinks
# Mai Tai
@ 1 oz aged Jamaican rum
@ 1 oz white rum
@ 0.5 oz orange curacao
@ 0.5 oz orgeat syrup
@ 0.75 oz fresh lime juice
> Shake all ingredients with crushed ice until the tin frosts.
> Pour unstrained into the glass (it will be full).
> Garnish with a mint sprig and the spent lime shell.
```

(The Old Fashioned above is favorited — the watch shows it in the
Favorites folder as well as under Classics.)

## Favorite toggling on the watch

The watch never re-serializes the whole pack to toggle a favorite.
`pack_toggle_favorite()` performs in-place text surgery on the stored
pack: it inserts `*\n` directly before the target recipe's `#` line, or
removes an existing `*` line from there. The result is re-validated
before it is committed to storage, and the change is forwarded to the
phone (`FavoriteChanged` AppMessage) so the phone's copy of the pack —
the source of truth — stays in sync.

## Transport

The pack text is split into chunks of at most 80 UTF-8 bytes (never
splitting a code point) and sent as AppMessage dictionaries:

| Key             | Direction   | Value                        |
|-----------------|-------------|------------------------------|
| RequestRecipes  | watch→phone | presence = "send the pack"   |
| PackIndex       | phone→watch | int32 chunk index (0-based)  |
| PackData        | phone→watch | string chunk (≤ 80 bytes)    |
| PackEnd         | phone→watch | presence = transfer complete |
| FavoriteChanged | watch→phone | presence = a favorite toggle |
| FavName         | watch→phone | string: recipe name          |
| FavOn           | watch→phone | int32 1 = favorited, 0 = not |

The guaranteed AppMessage inbox is 124 bytes for the whole dictionary,
hence the 80-byte chunks. The watch tracks the expected index; a gap
fails the sync (the phone paces chunks ~30 ms apart to avoid
outbox backpressure). On `PackEnd` the watch validates the pack,
writes it to persistent storage, and reloads the menu.

## Watch storage layout

The pack is stored through the key/value Storage API
(`persist_write_data` / `persist_read_data`, 256-byte value cap):

| Key | Type | Meaning                          |
|-----|------|----------------------------------|
| 0   | int  | storage format version (currently 1) |
| 1   | int  | number of chunk keys in use      |
| 2+i | data | chunk i (≤ 240 bytes)            |

A format-version mismatch or any missing chunk wipes storage and falls
back to the empty state. Pebble Time 2 allows 1 MB per app, so the
8 KB pack cap is generous.