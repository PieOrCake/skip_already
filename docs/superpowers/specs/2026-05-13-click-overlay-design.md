# Design: Click Position Overlay for Macro Editor
**Date:** 2026-05-13

## Scope

When the macro editor window is open, render numbered coloured circles on screen at each click's recorded position. The circles are draggable — moving one updates the X%/Y% coordinates in the editor working copy in real time. Consecutive circles are joined by a marching-ants animated dashed line. Each table row in the editor gains a small matching coloured circle indicator for cross-reference.

---

## 1. Colour Palette

Seven colours, cycling for macros with more than 7 clicks. Used identically on overlay circles and table row indicators.

```cpp
static const ImU32 kClickColours[] = {
    IM_COL32(231,  76,  60, 220),  // 0 red
    IM_COL32( 39, 174,  96, 220),  // 1 green
    IM_COL32( 41, 128, 185, 220),  // 2 blue
    IM_COL32(243, 156,  18, 220),  // 3 orange
    IM_COL32(155,  89, 182, 220),  // 4 purple
    IM_COL32( 26, 188, 156, 220),  // 5 teal
    IM_COL32(236, 240, 241, 220),  // 6 white
};
static constexpr int kNumClickColours = 7;

// Returns the colour for click index ci.
// Fill version uses alpha 80; border/indicator version uses alpha 220.
```

---

## 2. Overlay Circles

**Drawn by:** `UI_RenderClickOverlay()` via `ImGui::GetForegroundDrawList()`.

**Position:** `screenX = relX × io.DisplaySize.x`, `screenY = relY × io.DisplaySize.y`.

**Appearance (style B):**
- Filled circle: colour with alpha 80 (semi-transparent)
- Border ring: colour with alpha 220, 2px thickness, radius 18px
- Thin white contrast ring: `IM_COL32(255,255,255,160)`, 1px thickness, radius 19px
- Number label: centred white text, `"1"`…`"N"`. Use `ImGui::GetForegroundDrawList()->AddText()`.

**Hover cursor:** When the mouse is within 18px of a circle centre and no drag is active, change cursor to `ImGuiMouseCursor_ResizeAll` via `ImGui::SetMouseCursor`.

---

## 3. Marching Ants Lines

**Drawn by:** `UI_RenderClickOverlay()` between consecutive circle centres.

**Algorithm:** Custom dashed-line helper `DrawDashedLine(dl, p1, p2, col, dashLen, gapLen, offset)`:
- Compute total length and direction vector
- Walk from p1 to p2, alternating dash segments and gaps, starting at `offset` into the pattern
- `offset = fmod(ImGui::GetTime() * 40.0f, dashLen + gapLen)` — drives the march animation

**Appearance:** `IM_COL32(255, 255, 255, 140)`, dash 10px, gap 6px.

Lines are drawn before circles so circles render on top.

---

## 4. Drag Interaction

**Invisible fullscreen window** rendered each frame when `s_EditorOpen`:

```cpp
ImGui::SetNextWindowPos({0, 0});
ImGui::SetNextWindowSize(io.DisplaySize);
ImGui::SetNextWindowBgAlpha(0.0f);
ImGuiWindowFlags flags =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoNav |
    ImGuiWindowFlags_NoMove       | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing;
ImGui::Begin("##ClickDragOverlay", nullptr, flags);
```

For each click `ci`:
- `ImGui::SetCursorScreenPos({ screenX - 18, screenY - 18 })`
- `ImGui::InvisibleButton("##drag<ci>", { 36, 36 })`
- If `ImGui::IsItemActive()`:
  - `ImVec2 delta = ImGui::GetIO().MouseDelta`
  - `s_EditorMacro.clicks[ci].relX = clamp(relX + delta.x / displayW, 0, 1)`
  - `s_EditorMacro.clicks[ci].relY = clamp(relY + delta.y / displayH, 0, 1)`
- If `ImGui::IsItemHovered()`: set `ImGuiMouseCursor_ResizeAll`

`ImGui::End()` the overlay window after all buttons.

**Z-order:** `UI_RenderClickOverlay()` must be called *before* `UI_RenderMacroEditor()` in `UI_RenderOverlay()`. ImGui renders later-created windows on top, so calling the drag window first ensures the editor panel is topmost for mouse input. The foreground DrawList (circles, lines) is always on top regardless of window order.

**Real-time table sync:** `UI_RenderMacroEditor` reads from `s_EditorMacro.clicks[ci].relX/relY` each frame, so the X%/Y% fields in the table update immediately as the circle is dragged.

---

## 5. Editor Table Circle Indicators

In `UI_RenderMacroEditor`, the `#` column of each click row is modified:

1. Get `ImDrawList* wdl = ImGui::GetWindowDrawList()`
2. `ImVec2 pos = ImGui::GetCursorScreenPos()`
3. Draw small filled circle: `wdl->AddCircleFilled(pos + {8,8}, 8, fillColour)` where fillColour is `kClickColours[ci % kNumClickColours]` with alpha 120
4. Draw border: `wdl->AddCircle(pos + {8,8}, 8, kClickColours[ci % kNumClickColours], 16, 1.5f)`
5. Draw number text centred over it
6. `ImGui::Dummy({16, 16})` to advance the cursor past the drawn circle

---

## 6. New Function: `UI_RenderClickOverlay()`

`static void` in `UI.cpp`, called from `UI_RenderOverlay()` immediately after `UI_RenderMacroEditor()`.

Responsibilities (in this order):
1. Guard: return if `!s_EditorOpen` or index out of range or clicks empty
2. Get `io.DisplaySize`, compute screen positions for all clicks into a local `ImVec2` array
3. Draw dashed lines between consecutive pairs on foreground DrawList
4. Render the invisible drag window with `InvisibleButton` per click (mouse input only)
5. Draw circles and numbers on foreground DrawList (always on top of all windows)

---

## 7. Files Changed

| File | Change |
|------|--------|
| `src/UI.cpp` | Add `DrawDashedLine()` helper; add `UI_RenderClickOverlay()`; modify `#` column in editor table; call `UI_RenderClickOverlay()` from `UI_RenderOverlay()` |
