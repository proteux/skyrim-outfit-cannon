#pragma once

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "SKSEMenuFramework.h"

namespace outfitcannon::ui::theme {
    using namespace ImGuiMCP;

    // Cool slate + steel-blue accent — intentional, not default ImGui gray.
    inline constexpr ImVec4 Bg{0.07f, 0.08f, 0.10f, 0.96f};
    inline constexpr ImVec4 Panel{0.10f, 0.12f, 0.15f, 0.94f};
    inline constexpr ImVec4 Panel2{0.13f, 0.15f, 0.20f, 1.00f};
    inline constexpr ImVec4 Border{0.18f, 0.21f, 0.26f, 1.00f};
    inline constexpr ImVec4 Text{0.90f, 0.91f, 0.93f, 1.00f};
    inline constexpr ImVec4 Muted{0.55f, 0.58f, 0.63f, 1.00f};
    inline constexpr ImVec4 Accent{0.49f, 0.69f, 1.00f, 1.00f};
    inline constexpr ImVec4 AccentDim{0.23f, 0.35f, 0.55f, 1.00f};
    inline constexpr ImVec4 Selected{0.16f, 0.27f, 0.43f, 1.00f};
    inline constexpr ImVec4 SelectedHover{0.20f, 0.33f, 0.52f, 1.00f};
    // Current slot assignment in the catalog — amber, not the blue select accent.
    inline constexpr ImVec4 Assigned{0.32f, 0.27f, 0.10f, 1.00f};
    inline constexpr ImVec4 AssignedAccent{0.95f, 0.78f, 0.28f, 1.00f};
    inline constexpr ImVec4 Danger{0.85f, 0.45f, 0.42f, 1.00f};
    inline constexpr ImVec4 Ok{0.45f, 0.78f, 0.55f, 1.00f};

    inline ImU32 U32(const ImVec4& c) { return ColorConvertFloat4ToU32(c); }

    inline void Push() {
        PushStyleVar(ImGuiStyleVar_WindowRounding, 8.f);
        PushStyleVar(ImGuiStyleVar_ChildRounding, 6.f);
        PushStyleVar(ImGuiStyleVar_FrameRounding, 4.f);
        PushStyleVar(ImGuiStyleVar_PopupRounding, 5.f);
        PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 5.f);
        PushStyleVar(ImGuiStyleVar_GrabRounding, 3.f);
        PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.f, 10.f));
        PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(9.f, 5.f));
        PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.f, 6.f));
        PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(6.f, 4.f));
        PushStyleVar(ImGuiStyleVar_ScrollbarSize, 11.f);
        PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.f);
        PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.f);
        PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);

        PushStyleColor(ImGuiCol_Text, Text);
        PushStyleColor(ImGuiCol_TextDisabled, Muted);
        PushStyleColor(ImGuiCol_WindowBg, Bg);
        PushStyleColor(ImGuiCol_ChildBg, Panel);
        PushStyleColor(ImGuiCol_PopupBg, Panel2);
        PushStyleColor(ImGuiCol_Border, Border);
        PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0, 0, 0, 0));
        PushStyleColor(ImGuiCol_FrameBg, Panel2);
        PushStyleColor(ImGuiCol_FrameBgHovered, Selected);
        PushStyleColor(ImGuiCol_FrameBgActive, AccentDim);
        PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.06f, 0.07f, 0.09f, 1.f));
        PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.08f, 0.10f, 0.14f, 1.f));
        PushStyleColor(ImGuiCol_TitleBgCollapsed, ImVec4(0.06f, 0.07f, 0.09f, 1.f));
        PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.05f, 0.06f, 0.08f, 0.4f));
        PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.28f, 0.32f, 0.40f, 1.f));
        PushStyleColor(ImGuiCol_ScrollbarGrabHovered, AccentDim);
        PushStyleColor(ImGuiCol_ScrollbarGrabActive, Accent);
        PushStyleColor(ImGuiCol_CheckMark, Accent);
        PushStyleColor(ImGuiCol_SliderGrab, AccentDim);
        PushStyleColor(ImGuiCol_SliderGrabActive, Accent);
        PushStyleColor(ImGuiCol_Button, Panel2);
        PushStyleColor(ImGuiCol_ButtonHovered, Selected);
        PushStyleColor(ImGuiCol_ButtonActive, AccentDim);
        PushStyleColor(ImGuiCol_Header, Selected);
        PushStyleColor(ImGuiCol_HeaderHovered, SelectedHover);
        PushStyleColor(ImGuiCol_HeaderActive, AccentDim);
        PushStyleColor(ImGuiCol_Separator, Border);
        PushStyleColor(ImGuiCol_SeparatorHovered, AccentDim);
        PushStyleColor(ImGuiCol_SeparatorActive, Accent);
        PushStyleColor(ImGuiCol_ResizeGrip, Border);
        PushStyleColor(ImGuiCol_ResizeGripHovered, AccentDim);
        PushStyleColor(ImGuiCol_ResizeGripActive, Accent);
        PushStyleColor(ImGuiCol_Tab, Panel);
        PushStyleColor(ImGuiCol_TabHovered, Selected);
        PushStyleColor(ImGuiCol_TabActive, Selected);
        PushStyleColor(ImGuiCol_TableHeaderBg, Panel2);
        PushStyleColor(ImGuiCol_TableBorderStrong, Border);
        PushStyleColor(ImGuiCol_TableBorderLight, Border);
        PushStyleColor(ImGuiCol_TableRowBg, ImVec4(0, 0, 0, 0));
        PushStyleColor(ImGuiCol_TableRowBgAlt, ImVec4(1, 1, 1, 0.02f));
    }

    inline void Pop() {
        PopStyleColor(40);
        PopStyleVar(14);
    }

    inline void SectionLabel(const char* label) {
        TextColored(Muted, "%s", label);
    }

    inline void Badge(const char* text, bool accent = false) {
        const ImVec2 pad{7.f, 3.f};
        const ImVec2 ts = CalcTextSize(text);
        const ImVec2 p0 = GetCursorScreenPos();
        const ImVec2 p1{p0.x + ts.x + pad.x * 2.f, p0.y + ts.y + pad.y * 2.f};
        auto* dl = GetWindowDrawList();
        const ImU32 bg = accent ? U32(ImVec4(AccentDim.x, AccentDim.y, AccentDim.z, 0.55f)) : U32(Panel2);
        const ImU32 bd = accent ? U32(AccentDim) : U32(Border);
        const ImU32 fg = accent ? U32(Accent) : U32(Muted);
        ImDrawListManager::AddRectFilled(dl, p0, p1, bg, 4.f, 0);
        ImDrawListManager::AddRect(dl, p0, p1, bd, 4.f, 0, 1.f);
        ImDrawListManager::AddText(dl, ImVec2(p0.x + pad.x, p0.y + pad.y), fg, text);
        Dummy(ImVec2(p1.x - p0.x, p1.y - p0.y));
    }

    inline bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0)) {
        PushStyleColor(ImGuiCol_Button, AccentDim);
        PushStyleColor(ImGuiCol_ButtonHovered, SelectedHover);
        PushStyleColor(ImGuiCol_ButtonActive, Accent);
        PushStyleColor(ImGuiCol_Border, Accent);
        PushStyleColor(ImGuiCol_Text, Text);
        const bool clicked = Button(label, size);
        PopStyleColor(5);
        return clicked;
    }

    inline bool GhostButton(const char* label, const ImVec2& size = ImVec2(0, 0)) {
        PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        PushStyleColor(ImGuiCol_ButtonHovered, Selected);
        PushStyleColor(ImGuiCol_ButtonActive, AccentDim);
        PushStyleColor(ImGuiCol_Border, Border);
        const bool clicked = Button(label, size);
        PopStyleColor(4);
        return clicked;
    }

    // Compact favorite-slot chip for the NDND strip.
    inline bool FavChip(const char* id, const char* label, bool filled, bool selected, bool emptySlot) {
        PushID(id);
        const ImVec2 pad{10.f, 4.f};
        const ImVec2 ts = CalcTextSize(label);
        const float h = ts.y + pad.y * 2.f;
        const float minW = emptySlot ? 64.f : 36.f;
        const float w = ts.x + pad.x * 2.f > minW ? ts.x + pad.x * 2.f : minW;
        const ImVec2 p0 = GetCursorScreenPos();
        const ImVec2 p1{p0.x + w, p0.y + h};
        const bool hovered = IsMouseHoveringRect(p0, p1);
        auto* dl = GetWindowDrawList();
        ImVec4 bg = emptySlot ? ImVec4(Panel2.x, Panel2.y, Panel2.z, 0.55f) : Panel2;
        ImVec4 bd = Border;
        ImVec4 fg = emptySlot ? Muted : Text;
        if (selected) {
            bg = Selected;
            bd = Accent;
            fg = Accent;
        } else if (hovered) {
            bg = SelectedHover;
            bd = AccentDim;
        } else if (filled) {
            bd = AccentDim;
        }
        ImDrawListManager::AddRectFilled(dl, p0, p1, U32(bg), 5.f, 0);
        ImDrawListManager::AddRect(dl, p0, p1, U32(bd), 5.f, 0, selected ? 1.5f : 1.f);
        ImDrawListManager::AddText(dl, ImVec2(p0.x + (w - ts.x) * 0.5f, p0.y + pad.y), U32(fg), label);
        InvisibleButton("##chip", ImVec2(w, h));
        const bool clicked = IsItemClicked();
        PopID();
        return clicked;
    }

    inline std::string EllipsizeToWidth(const char* text, float maxW) {
        if (!text || !*text) {
            return {};
        }
        if (maxW <= 0.f || CalcTextSize(text).x <= maxW) {
            return text;
        }
        std::string s(text);
        while (s.size() > 1) {
            // Drop a whole UTF-8 character, then any dots already there so "..." never doubles up.
            while (s.size() > 1 && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) {
                s.pop_back();
            }
            s.pop_back();
            while (!s.empty() && s.back() == '.') {
                s.pop_back();
            }
            if (CalcTextSize((s + "...").c_str()).x <= maxW) {
                return s + "...";
            }
        }
        return "...";
    }

    // Word-wrap into up to maxLines; last line ellipsized if anything remains.
    inline std::vector<std::string> WrapToLines(const char* text, float maxW, int maxLines) {
        std::vector<std::string> lines;
        if (!text || !*text || maxLines <= 0) {
            return lines;
        }
        if (maxW < 8.f) {
            lines.push_back(EllipsizeToWidth(text, maxW));
            return lines;
        }

        std::string word;
        std::string line;
        bool truncated = false;

        auto pushLine = [&](std::string s, bool allowMore) {
            if (static_cast<int>(lines.size()) >= maxLines) {
                truncated = true;
                return false;
            }
            if (!allowMore && static_cast<int>(lines.size()) + 1 >= maxLines) {
                // Final line — ellipsize if needed.
                lines.push_back(EllipsizeToWidth(s.c_str(), maxW));
                return false;
            }
            lines.push_back(std::move(s));
            return static_cast<int>(lines.size()) < maxLines;
        };

        auto commitWord = [&](bool moreComing) {
            if (word.empty()) {
                return true;
            }
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (CalcTextSize(candidate.c_str()).x <= maxW) {
                line = candidate;
                word.clear();
                return true;
            }
            if (!line.empty()) {
                if (!pushLine(line, moreComing || !word.empty())) {
                    // No room for remaining word.
                    truncated = true;
                    word.clear();
                    line.clear();
                    return false;
                }
                line.clear();
            }
            if (CalcTextSize(word.c_str()).x <= maxW) {
                line = word;
                word.clear();
                return true;
            }
            // Single oversized word.
            truncated = true;
            pushLine(EllipsizeToWidth(word.c_str(), maxW), false);
            word.clear();
            return false;
        };

        for (const char* p = text;; ++p) {
            const char c = *p;
            const bool end = c == '\0';
            if (end || c == ' ' || c == '\n' || c == '\t') {
                if (!commitWord(!end)) {
                    break;
                }
                if (c == '\n') {
                    if (!pushLine(line, true)) {
                        break;
                    }
                    line.clear();
                }
                if (end) {
                    break;
                }
            } else {
                word.push_back(c);
            }
        }
        if (!line.empty()) {
            if (truncated || static_cast<int>(lines.size()) + 1 >= maxLines) {
                // Prefer showing an ellipsis when we know content was cut.
                if (truncated) {
                    line = EllipsizeToWidth((line + "...").c_str(), maxW);
                }
            }
            pushLine(line, false);
        } else if (truncated && !lines.empty() && lines.back().find("...") == std::string::npos) {
            lines.back() = EllipsizeToWidth((lines.back() + "...").c_str(), maxW);
        }

        if (lines.empty()) {
            lines.push_back(EllipsizeToWidth(text, maxW));
        }
        return lines;
    }

    inline float LineHeight() { return GetTextLineHeight(); }

    inline void MaybeTooltip(bool hovered, bool truncated, const char* title, const char* detail) {
        if (!hovered || !truncated) {
            return;
        }
        if (BeginTooltip()) {
            if (title && *title) {
                TextUnformatted(title);
            }
            if (detail && *detail) {
                PushTextWrapPos(GetFontSize() * 28.f);
                TextDisabled("%s", detail);
                PopTextWrapPos();
            }
            EndTooltip();
        }
    }

    struct SlotCardResult {
        bool selected = false;
        bool clear = false;
        bool toggleLock = false;
    };

    // Clear (×) hit target on slot cards — keep glyph centered in this square.
    inline constexpr float kSlotClearSize = 24.f;
    inline constexpr float kSlotClearReserve = 26.f;

    inline float SlotCardHeight(const char* value, bool empty, float width, bool canClear) {
        const float pad = 7.f;
        const float labelH = LineHeight();
        const float valueMaxW = width - pad * 2.f - (canClear ? kSlotClearReserve : 0.f);
        const auto lines = empty ? std::vector<std::string>{"Empty"} : WrapToLines(value && *value ? value : "Empty", valueMaxW, 2);
        const float gap = 3.f;
        return pad + labelH + gap + labelH * static_cast<float>(lines.size()) + pad;
    }

    inline SlotCardResult SlotCard(const char* id, const char* slotName, const char* value, bool empty, bool canClear,
                                   bool isSelected, bool occupyHighlight, bool managed, bool locked, bool canLock,
                                   float width, float height) {
        SlotCardResult out;
        PushID(id);
        const ImVec2 p0 = GetCursorScreenPos();
        const bool pressed = InvisibleButton("##card", ImVec2(width, height));
        const bool hovered = IsItemHovered();
        if (canLock && hovered && IsMouseClicked(ImGuiMouseButton_Right)) {
            out.toggleLock = true;
        }
        auto* dl = GetWindowDrawList();

        ImVec4 fill = Panel2;
        fill.w = managed ? 0.92f : 0.55f;
        if (occupyHighlight) {
            fill = ImVec4(AccentDim.x, AccentDim.y, AccentDim.z, managed ? 0.85f : 0.65f);
        } else if (isSelected) {
            fill = Selected;
        } else if (hovered) {
            fill = SelectedHover;
            fill.w = managed ? 1.f : 0.7f;
        }
        ImU32 borderCol = U32(Border);
        float borderThick = 1.f;
        if (locked) {
            borderCol = U32(AssignedAccent);
            borderThick = occupyHighlight || isSelected ? 2.f : 1.5f;
        } else if (occupyHighlight) {
            borderCol = U32(Accent);
            borderThick = 2.f;
        } else if (isSelected) {
            borderCol = U32(Accent);
            borderThick = 1.5f;
        }
        const ImVec2 p1{p0.x + width, p0.y + height};
        ImDrawListManager::AddRectFilled(dl, p0, p1, U32(fill), 5.f, 0);
        ImDrawListManager::AddRect(dl, p0, p1, borderCol, 5.f, 0, borderThick);

        const float pad = 7.f;
        const float valueMaxW = width - pad * 2.f - (canClear ? kSlotClearReserve : 0.f);
        const char* rawValue = empty ? "Empty" : (value && *value ? value : "Empty");
        const auto valueLines = WrapToLines(rawValue, valueMaxW, 2);
        bool truncated = false;
        for (const auto& ln : valueLines) {
            if (ln.find("...") != std::string::npos) {
                truncated = true;
                break;
            }
        }
        if (!truncated && !empty && CalcTextSize(rawValue).x > valueMaxW * 1.8f) {
            truncated = true;
        }

        ImDrawListManager::PushClipRect(dl, p0, p1, true);
        const char* lockMark = locked ? "L " : "";
        const ImVec2 labelPos{p0.x + pad, p0.y + pad};
        if (locked) {
            ImDrawListManager::AddText(dl, labelPos, U32(AssignedAccent), lockMark);
            ImDrawListManager::AddText(dl, ImVec2(labelPos.x + CalcTextSize(lockMark).x, labelPos.y), U32(Muted),
                                       slotName);
        } else {
            ImDrawListManager::AddText(dl, labelPos, U32(Muted), slotName);
        }
        float y = p0.y + pad + LineHeight() + 3.f;
        for (const auto& ln : valueLines) {
            ImDrawListManager::AddText(dl, ImVec2(p0.x + pad, y), empty ? U32(Muted) : U32(Text), ln.c_str());
            y += LineHeight();
        }
        ImDrawListManager::PopClipRect(dl);

        if (canClear) {
            const ImVec2 clearMin{p0.x + width - kSlotClearSize - 1.f, p0.y + 1.f};
            const ImVec2 clearMax{clearMin.x + kSlotClearSize, clearMin.y + kSlotClearSize};
            const ImVec2 mouse = GetMousePos();
            const bool overClear = hovered && mouse.x >= clearMin.x && mouse.x <= clearMax.x &&
                                   mouse.y >= clearMin.y && mouse.y <= clearMax.y;

            const char* clearLabel = "×";
            const ImVec2 cts = CalcTextSize(clearLabel);
            // Center the glyph in the hit rect (old layout pinned text top and hit top,
            // so the visible × sat below the clickable zone).
            const ImVec2 clearPos{clearMin.x + (kSlotClearSize - cts.x) * 0.5f,
                                  clearMin.y + (kSlotClearSize - cts.y) * 0.5f};
            ImDrawListManager::AddText(dl, clearPos, overClear ? U32(Danger) : U32(Muted), clearLabel);
            if (pressed && overClear) {
                out.clear = true;
            } else if (pressed) {
                out.selected = true;
            }
        } else if (pressed) {
            out.selected = true;
        }

        if (hovered && !out.clear) {
            if (truncated) {
                MaybeTooltip(true, true, rawValue, slotName);
            } else if (canLock) {
                SetTooltip("Right-click to %s (Strip skips locked)", locked ? "unlock" : "lock");
            }
        }
        PopID();
        return out;
    }

    // Compact slot pill for the paper-doll view (select / clear / right-click lock).
    inline float SlotChipHeight() { return LineHeight() + 8.f; }

    inline SlotCardResult SlotChip(const char* id, const char* slotName, const char* value, bool empty, bool canClear,
                                   bool isSelected, bool occupyHighlight, bool managed, bool locked, bool canLock,
                                   float width, bool emphasized = false) {
        SlotCardResult out;
        PushID(id);
        const float h = SlotChipHeight();
        const float w = width > 0.f ? width : 72.f;
        const ImVec2 p0 = GetCursorScreenPos();
        // AllowOverlap so later chips (and this chip over hubs) win hit-testing.
        const bool pressed = InvisibleButton("##chip", ImVec2(w, h), ImGuiButtonFlags_AllowOverlap);
        const bool hovered = IsItemHovered();
        if (canLock && hovered && IsMouseClicked(ImGuiMouseButton_Right)) {
            out.toggleLock = true;
        }
        auto* dl = GetWindowDrawList();

        ImVec4 fill = Panel2;
        fill.w = managed ? 0.92f : 0.55f;
        if (emphasized) {
            fill = ImVec4(AccentDim.x, AccentDim.y, AccentDim.z, 0.92f);
        }
        if (occupyHighlight) {
            fill = ImVec4(AccentDim.x, AccentDim.y, AccentDim.z, managed || emphasized ? 0.95f : 0.65f);
        } else if (isSelected) {
            fill = Selected;
        } else if (hovered) {
            fill = SelectedHover;
            fill.w = managed || emphasized ? 1.f : 0.7f;
        }
        ImU32 borderCol = U32(Border);
        float borderThick = 1.f;
        if (emphasized) {
            borderCol = U32(Accent);
            borderThick = 2.f;
        }
        if (locked) {
            borderCol = U32(AssignedAccent);
            borderThick = occupyHighlight || isSelected || emphasized ? 2.f : 1.5f;
        } else if (occupyHighlight || isSelected) {
            borderCol = U32(Accent);
            borderThick = occupyHighlight ? 2.f : 1.5f;
        }
        const ImVec2 p1{p0.x + w, p0.y + h};
        ImDrawListManager::AddRectFilled(dl, p0, p1, U32(fill), 4.f, 0);
        ImDrawListManager::AddRect(dl, p0, p1, borderCol, 4.f, 0, borderThick);
        if (emphasized) {
            // Soft outer glow so fan chips read above region hubs.
            ImDrawListManager::AddRect(dl, ImVec2(p0.x - 1.f, p0.y - 1.f), ImVec2(p1.x + 1.f, p1.y + 1.f),
                                       U32(ImVec4(Accent.x, Accent.y, Accent.z, 0.35f)), 5.f, 0, 1.f);
        }

        const float padX = 5.f;
        const float clearReserve = canClear ? 14.f : 0.f;
        float x = p0.x + padX;
        const float textY = p0.y + (h - LineHeight()) * 0.5f;

        if (!empty) {
            const float r = 3.f;
            ImDrawListManager::AddCircleFilled(dl, ImVec2(x + r, p0.y + h * 0.5f), r, U32(Accent), 12);
            x += r * 2.f + 3.f;
        }
        if (locked) {
            ImDrawListManager::AddText(dl, ImVec2(x, textY), U32(AssignedAccent), "L ");
            x += CalcTextSize("L ").x;
        }
        const float nameMax = (p0.x + w - clearReserve - padX) - x;
        const std::string nameShown = EllipsizeToWidth(slotName && *slotName ? slotName : "?", nameMax);
        ImDrawListManager::AddText(dl, ImVec2(x, textY), emphasized ? U32(Text) : U32(Muted), nameShown.c_str());

        if (canClear) {
            const float clearSz = 14.f;
            const ImVec2 clearMin{p0.x + w - clearSz - 1.f, p0.y + (h - clearSz) * 0.5f};
            const ImVec2 clearMax{clearMin.x + clearSz, clearMin.y + clearSz};
            const ImVec2 mouse = GetMousePos();
            const bool overClear = hovered && mouse.x >= clearMin.x && mouse.x <= clearMax.x && mouse.y >= clearMin.y &&
                                   mouse.y <= clearMax.y;
            const char* clearLabel = "×";
            const ImVec2 cts = CalcTextSize(clearLabel);
            ImDrawListManager::AddText(dl,
                                       ImVec2(clearMin.x + (clearSz - cts.x) * 0.5f, clearMin.y + (clearSz - cts.y) * 0.5f),
                                       overClear ? U32(Danger) : U32(Muted), clearLabel);
            if (pressed && overClear) {
                out.clear = true;
            } else if (pressed) {
                out.selected = true;
            }
        } else if (pressed) {
            out.selected = true;
        }

        if (hovered && !out.clear) {
            const char* rawValue = empty ? "Empty" : (value && *value ? value : "Empty");
            if (BeginTooltip()) {
                TextUnformatted(slotName && *slotName ? slotName : "?");
                TextDisabled("%s", rawValue);
                if (canLock) {
                    TextDisabled("Right-click to %s", locked ? "unlock" : "lock");
                }
                EndTooltip();
            }
        }
        PopID();
        return out;
    }

    // Circular region hub for the paper-doll radial groups.
    inline float RegionHubSize() { return 46.f; }

    inline bool RegionHub(const char* id, const char* label, int filled, int total, bool open, bool hasSelected,
                          bool hasOccupy) {
        PushID(id);
        const float sz = RegionHubSize();
        const ImVec2 p0 = GetCursorScreenPos();
        const ImVec2 center{p0.x + sz * 0.5f, p0.y + sz * 0.5f};
        const bool pressed = InvisibleButton("##hub", ImVec2(sz, sz));
        const bool hovered = IsItemHovered();
        auto* dl = GetWindowDrawList();

        ImVec4 fill = Panel2;
        fill.w = 0.95f;
        if (open || hasSelected) {
            fill = Selected;
        } else if (hovered) {
            fill = SelectedHover;
        }
        ImU32 borderCol = U32(Border);
        float borderThick = 1.5f;
        if (open || hasOccupy) {
            borderCol = U32(Accent);
            borderThick = 2.f;
        } else if (hasSelected) {
            borderCol = U32(Accent);
            borderThick = 1.5f;
        }
        ImDrawListManager::AddCircleFilled(dl, center, sz * 0.5f - 1.f, U32(fill), 28);
        ImDrawListManager::AddCircle(dl, center, sz * 0.5f - 1.f, borderCol, 28, borderThick);

        const ImVec2 labelSz = CalcTextSize(label);
        ImDrawListManager::AddText(dl, ImVec2(center.x - labelSz.x * 0.5f, center.y - LineHeight() * 0.85f), U32(Text),
                                   label);
        char countBuf[16];
        std::snprintf(countBuf, sizeof(countBuf), "%d/%d", filled, total);
        const ImVec2 countSz = CalcTextSize(countBuf);
        ImDrawListManager::AddText(dl, ImVec2(center.x - countSz.x * 0.5f, center.y + 1.f), U32(Muted), countBuf);

        if (hovered) {
            SetTooltip("%s - click to %s slots", label, open ? "hide" : "show");
        }
        PopID();
        return pressed;
    }

    struct CatalogRowResult {
        bool clicked = false;
        bool hovered = false;
        bool toggleExpand = false;
    };

    inline float CatalogRowHeight(const char* name, const char* meta, float width, float indent) {
        const float padY = 6.f;
        const float textW = width - 20.f - indent;
        const auto nameLines = WrapToLines(name && *name ? name : "?", textW, 3);
        const float metaH = (meta && *meta) ? LineHeight() + 2.f : 0.f;
        return padY + LineHeight() * static_cast<float>(nameLines.size()) + metaH + padY;
    }

    inline CatalogRowResult CatalogRow(const char* id, const char* name, const char* meta, bool active, float width,
                                       float indent = 0.f) {
        CatalogRowResult out;
        PushID(id);
        const float textW = width - 20.f - indent;
        const auto nameLines = WrapToLines(name && *name ? name : "?", textW, 3);
        const std::string metaShown =
            (meta && *meta) ? EllipsizeToWidth(meta, textW) : std::string{};
        const float height = CatalogRowHeight(name, meta, width, indent);
        const ImVec2 p0 = GetCursorScreenPos();
        if (InvisibleButton("##row", ImVec2(width, height))) {
            out.clicked = true;
        }
        out.hovered = IsItemHovered();
        auto* dl = GetWindowDrawList();
        if (active || out.hovered) {
            // Active = currently assigned to the selected slot (amber); hover stays cool blue.
            const ImU32 bg = U32(active ? Assigned : ImVec4(Selected.x, Selected.y, Selected.z, 0.45f));
            const ImU32 bar = U32(active ? AssignedAccent : Accent);
            ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + width, p0.y + height), bg, 4.f, 0);
            ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + 3.f, p0.y + height), bar, 2.f, 0);
        }
        ImDrawListManager::AddRectFilled(dl, ImVec2(p0.x + 6.f, p0.y + height - 1.f),
                                         ImVec2(p0.x + width - 6.f, p0.y + height),
                                         U32(ImVec4(Border.x, Border.y, Border.z, 0.55f)), 0.f, 0);

        const float textX = p0.x + 10.f + indent;
        const float padY = 6.f;
        ImDrawListManager::PushClipRect(dl, p0, ImVec2(p0.x + width, p0.y + height), true);
        float y = p0.y + padY;
        for (const auto& ln : nameLines) {
            ImDrawListManager::AddText(dl, ImVec2(textX, y), U32(Text), ln.c_str());
            y += LineHeight();
        }
        if (!metaShown.empty()) {
            y += 2.f;
            ImDrawListManager::AddText(dl, ImVec2(textX, y), U32(Muted), metaShown.c_str());
        }
        ImDrawListManager::PopClipRect(dl);

        bool truncated = false;
        for (const auto& ln : nameLines) {
            if (ln.find("...") != std::string::npos) {
                truncated = true;
                break;
            }
        }
        if (!truncated && meta && *meta && metaShown.find("...") != std::string::npos) {
            truncated = true;
        }
        if (!truncated && name && CalcTextSize(name).x > textW * 2.8f) {
            truncated = true;
        }
        MaybeTooltip(out.hovered, truncated || (name && std::strlen(name) > 48), name, meta);

        PopID();
        return out;
    }

    // Collapsed family row: chevron toggles expand; body previews/selects the preferred variant.
    inline CatalogRowResult CatalogGroupRow(const char* id, const char* name, const char* meta, bool expanded,
                                            bool active, float width) {
        CatalogRowResult out;
        PushID(id);
        const float chevronW = 22.f;
        const float textW = width - chevronW - 16.f;
        const auto nameLines = WrapToLines(name && *name ? name : "?", textW, 2);
        const std::string metaShown = (meta && *meta) ? EllipsizeToWidth(meta, textW) : std::string{};
        const float padY = 6.f;
        const float height =
            padY + LineHeight() * static_cast<float>(nameLines.size()) + (metaShown.empty() ? 0.f : LineHeight() + 2.f) +
            padY;
        const ImVec2 p0 = GetCursorScreenPos();

        SetCursorScreenPos(p0);
        if (InvisibleButton("##exp", ImVec2(chevronW, height))) {
            out.toggleExpand = true;
        }
        const bool chevronHover = IsItemHovered();

        SetCursorScreenPos(ImVec2(p0.x + chevronW, p0.y));
        if (InvisibleButton("##body", ImVec2(width - chevronW, height))) {
            out.clicked = true;
        }
        out.hovered = IsItemHovered() || chevronHover;

        auto* dl = GetWindowDrawList();
        if (active || out.hovered) {
            const ImU32 bg = U32(active ? Assigned : ImVec4(Selected.x, Selected.y, Selected.z, 0.45f));
            const ImU32 bar = U32(active ? AssignedAccent : Accent);
            ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + width, p0.y + height), bg, 4.f, 0);
            ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + 3.f, p0.y + height), bar, 2.f, 0);
        }
        ImDrawListManager::AddRectFilled(dl, ImVec2(p0.x + 6.f, p0.y + height - 1.f),
                                         ImVec2(p0.x + width - 6.f, p0.y + height),
                                         U32(ImVec4(Border.x, Border.y, Border.z, 0.55f)), 0.f, 0);

        // Drawn, not text: the menu font has no triangle glyphs.
        const ImVec2 c(p0.x + 12.f, p0.y + height * 0.5f);
        const ImU32 chevronCol = U32(chevronHover ? Accent : Muted);
        if (expanded) {
            ImDrawListManager::AddTriangleFilled(dl, ImVec2(c.x - 5.f, c.y - 3.f), ImVec2(c.x + 5.f, c.y - 3.f),
                                                 ImVec2(c.x, c.y + 4.f), chevronCol);
        } else {
            ImDrawListManager::AddTriangleFilled(dl, ImVec2(c.x - 3.f, c.y - 5.f), ImVec2(c.x + 4.f, c.y),
                                                 ImVec2(c.x - 3.f, c.y + 5.f), chevronCol);
        }

        const float textX = p0.x + chevronW + 4.f;
        ImDrawListManager::PushClipRect(dl, p0, ImVec2(p0.x + width, p0.y + height), true);
        float y = p0.y + padY;
        for (const auto& ln : nameLines) {
            ImDrawListManager::AddText(dl, ImVec2(textX, y), U32(Text), ln.c_str());
            y += LineHeight();
        }
        if (!metaShown.empty()) {
            y += 2.f;
            ImDrawListManager::AddText(dl, ImVec2(textX, y), U32(Muted), metaShown.c_str());
        }
        ImDrawListManager::PopClipRect(dl);

        bool truncated = false;
        for (const auto& ln : nameLines) {
            if (ln.find("...") != std::string::npos) {
                truncated = true;
            }
        }
        MaybeTooltip(out.hovered, truncated || (meta && metaShown.find("...") != std::string::npos), name, meta);

        SetCursorScreenPos(ImVec2(p0.x, p0.y + height));
        Dummy(ImVec2(width, 0));
        PopID();
        return out;
    }
}
