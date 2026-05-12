# Click Position Overlay Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Render draggable numbered circles on screen at each recorded click position when the macro editor is open, connected by animated marching-ants lines, with matching coloured indicators in the editor table.

**Architecture:** All changes are in `src/UI.cpp`. A colour palette constant and `DrawDashedLine` helper are added at file scope. `UI_RenderClickOverlay()` renders the overlay — marching ants, an invisible drag window, and foreground circles. It is called *before* `UI_RenderMacroEditor()` in `UI_RenderOverlay()` so the editor panel sits on top for mouse input. The table `#` column gets a small matching circle indicator replacing the plain text number.

**Tech Stack:** C++17, ImGui (DrawList, InvisibleButton, GetForegroundDrawList), MinGW cross-compile.

> **No unit test framework.** Verification is build success + manual in-game inspection. Build: `cmake -B build -S . && cmake --build build` from `/home/tony/Dev/skip_already`.

---

## File Map

| File | Change |
|------|--------|
| `src/UI.cpp` | Add colour palette constant + `DrawDashedLine` helper near top of file; add `UI_RenderClickOverlay()`; modify `#` column in editor table; update `UI_RenderOverlay()` call order |

---

## Task 1: Colour palette, DrawDashedLine, and UI_RenderClickOverlay

**Files:**
- Modify: `src/UI.cpp`

- [ ] **Step 1: Add colour palette constant and DrawDashedLine helper**

In `src/UI.cpp`, find the static state block near the top of the file:

```cpp
static bool  s_EditorOpen    = false;
static int   s_EditorIndex   = -1;
static Macro s_EditorMacro   = {};
static char  s_EditorNameBuf[128] = {};
```

Insert the following immediately after this block (before any function definitions):

```cpp
static const ImU32 kClickColours[7] = {
    IM_COL32(231,  76,  60, 220),
    IM_COL32( 39, 174,  96, 220),
    IM_COL32( 41, 128, 185, 220),
    IM_COL32(243, 156,  18, 220),
    IM_COL32(155,  89, 182, 220),
    IM_COL32( 26, 188, 156, 220),
    IM_COL32(236, 240, 241, 220),
};
static constexpr int kNumClickColours = 7;

static void DrawDashedLine(ImDrawList* dl, ImVec2 p1, ImVec2 p2, ImU32 col,
                           float dashLen, float gapLen, float offset)
{
    float dx = p2.x - p1.x, dy = p2.y - p1.y;
    float totalLen = sqrtf(dx*dx + dy*dy);
    if (totalLen < 1.0f) return;
    float nx = dx / totalLen, ny = dy / totalLen;
    float period = dashLen + gapLen;
    for (float d = -fmodf(offset, period); d < totalLen; d += period) {
        float a = std::max(d, 0.0f);
        float b = std::min(d + dashLen, totalLen);
        if (b > a)
            dl->AddLine(ImVec2(p1.x + nx*a, p1.y + ny*a),
                        ImVec2(p1.x + nx*b, p1.y + ny*b), col, 1.5f);
    }
}
```

`sqrtf` and `fmodf` are in `<cmath>`, already included via `imgui.h`. `std::max`/`std::min` are in `<algorithm>`, already included.

- [ ] **Step 2: Add UI_RenderClickOverlay() before UI_RenderOverlay**

Find the line `void UI_RenderOverlay()` and insert the following complete function immediately before it:

```cpp
static void UI_RenderClickOverlay()
{
    if (!s_EditorOpen || s_EditorIndex < 0 || s_EditorIndex >= (int)g_Macros.size())
        return;
    int n = (int)s_EditorMacro.clicks.size();
    if (n == 0) return;

    ImGuiIO& io = ImGui::GetIO();
    float dw = io.DisplaySize.x, dh = io.DisplaySize.y;

    // Compute screen positions for all clicks
    std::vector<ImVec2> pts(n);
    for (int ci = 0; ci < n; ++ci)
        pts[ci] = { s_EditorMacro.clicks[ci].relX * dw,
                    s_EditorMacro.clicks[ci].relY * dh };

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float offset = fmodf((float)ImGui::GetTime() * 40.0f, 16.0f); // period = 10+6

    // 1. Marching ants lines between consecutive circles
    for (int ci = 0; ci < n - 1; ++ci)
        DrawDashedLine(dl, pts[ci], pts[ci + 1], IM_COL32(255, 255, 255, 140),
                       10.0f, 6.0f, offset);

    // 2. Invisible fullscreen drag window — must be created BEFORE editor window
    //    so the editor panel renders on top and keeps its own mouse focus.
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##ClickDragOverlay", nullptr,
        ImGuiWindowFlags_NoDecoration        | ImGuiWindowFlags_NoNav           |
        ImGuiWindowFlags_NoMove              | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing);

    for (int ci = 0; ci < n; ++ci) {
        ImGui::SetCursorScreenPos(ImVec2(pts[ci].x - 18.0f, pts[ci].y - 18.0f));
        ImGui::PushID(ci);
        ImGui::InvisibleButton("##drag", ImVec2(36.0f, 36.0f));
        if (ImGui::IsItemActive()) {
            auto& c = s_EditorMacro.clicks[ci];
            c.relX = std::clamp(c.relX + io.MouseDelta.x / dw, 0.0f, 1.0f);
            c.relY = std::clamp(c.relY + io.MouseDelta.y / dh, 0.0f, 1.0f);
            pts[ci] = { c.relX * dw, c.relY * dh };
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        ImGui::PopID();
    }
    ImGui::End();

    // 3. Circles and numbers on foreground DrawList (always renders on top)
    constexpr float kR = 18.0f;
    for (int ci = 0; ci < n; ++ci) {
        ImU32 col  = kClickColours[ci % kNumClickColours];
        ImU32 fill = (col & 0x00FFFFFFu) | (80u << 24);
        dl->AddCircleFilled(pts[ci], kR, fill, 32);
        dl->AddCircle(pts[ci], kR, col, 32, 2.0f);
        dl->AddCircle(pts[ci], kR + 1.5f, IM_COL32(255, 255, 255, 100), 32, 1.0f);
        char buf[4];
        snprintf(buf, sizeof(buf), "%d", ci + 1);
        ImVec2 tsz = ImGui::CalcTextSize(buf);
        dl->AddText(ImVec2(pts[ci].x - tsz.x * 0.5f, pts[ci].y - tsz.y * 0.5f),
                    IM_COL32(255, 255, 255, 255), buf);
    }
}
```

- [ ] **Step 3: Update UI_RenderOverlay to call UI_RenderClickOverlay first**

Find the opening of `UI_RenderOverlay`:

```cpp
void UI_RenderOverlay()
{
    UI_RenderMacroEditor();
```

Change to:

```cpp
void UI_RenderOverlay()
{
    UI_RenderClickOverlay();
    UI_RenderMacroEditor();
```

- [ ] **Step 4: Build**

```bash
cmake -B build -S . && cmake --build build
```

Expected: build succeeds. Opening the macro editor should now show circles at each recorded click position, with animated dashed lines between them. Dragging a circle updates the X%/Y% values in the table in real time.

- [ ] **Step 5: Commit**

```bash
git add src/UI.cpp
git commit -m "feat: add draggable click position overlay to macro editor"
```

---

## Task 2: Circle indicators in editor table rows

**Files:**
- Modify: `src/UI.cpp`

Each row in the editor click table currently shows a plain number in the `#` column. Replace it with a small filled circle matching the overlay colour, with the number centred inside.

- [ ] **Step 1: Replace the # column text with a circle indicator**

In `src/UI.cpp`, inside `UI_RenderMacroEditor()`, find:

```cpp
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%d", ci + 1);
```

Replace with:

```cpp
            ImGui::TableSetColumnIndex(0);
            {
                ImDrawList* wdl = ImGui::GetWindowDrawList();
                ImVec2 cp  = ImGui::GetCursorScreenPos();
                ImU32 ccol = kClickColours[ci % kNumClickColours];
                ImU32 cfill = (ccol & 0x00FFFFFFu) | (120u << 24);
                wdl->AddCircleFilled(ImVec2(cp.x + 8.0f, cp.y + 8.0f), 8.0f, cfill, 16);
                wdl->AddCircle(ImVec2(cp.x + 8.0f, cp.y + 8.0f), 8.0f, ccol, 16, 1.5f);
                char nbuf[4];
                snprintf(nbuf, sizeof(nbuf), "%d", ci + 1);
                ImVec2 tsz = ImGui::CalcTextSize(nbuf);
                wdl->AddText(ImVec2(cp.x + 8.0f - tsz.x * 0.5f, cp.y + 8.0f - tsz.y * 0.5f),
                             IM_COL32(255, 255, 255, 255), nbuf);
                ImGui::Dummy(ImVec2(16.0f, 16.0f));
            }
```

`ImGui::Dummy` advances the layout cursor past the drawn circle so ImGui's row height accounts for the 16×16 drawn area. The `GetWindowDrawList` draws within the current window, appearing at the correct z-layer inside the table.

- [ ] **Step 2: Build**

```bash
cmake -B build -S . && cmake --build build
```

Expected: build succeeds. Each row in the editor table now shows a small coloured circle with the click number inside, matching the colour of the corresponding on-screen overlay circle.

- [ ] **Step 3: Manual verification**

Deploy `build/SkipAlready.dll` to `GW2/addons/SkipAlready.dll` and launch GW2.

Check:
- Open settings → click Edit on any macro with 2+ clicks
- Numbered coloured circles appear on screen at each click's recorded position
- Dashed white lines connect them in sequence, visibly animating (marching)
- Hovering a circle shows the move cursor
- Dragging a circle moves it; the X%/Y% values in the corresponding table row update immediately
- After dragging and clicking Save, the next macro playback uses the new coordinates
- Editor table rows show small coloured circles matching the overlay circles
- Closing the editor removes all overlay circles and lines
- Macros with 8+ clicks cycle colours correctly (click 8 = red again)

- [ ] **Step 4: Commit**

```bash
git add src/UI.cpp
git commit -m "feat: add coloured circle indicators to macro editor click table rows"
```
