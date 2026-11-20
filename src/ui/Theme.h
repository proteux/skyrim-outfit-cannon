#pragma once

#include <string>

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

    inline std::string EllipsizeToWidth(const char* text, float maxW) {
        if (!text || !*text) {
            return {};
        }
        if (CalcTextSize(text).x <= maxW) {
            return text;
        }
        std::string s(text);
        while (s.size() > 1) {
            s.pop_back();
            if (CalcTextSize((s + "…").c_str()).x <= maxW) {
                return s + "…";
            }
        }
        return "…";
    }

    struct SlotCardResult {
        bool selected = false;
        bool clear = false;
    };

    inline SlotCardResult SlotCard(const char* id, const char* slotName, const char* value, bool empty, bool canClear,
                                   bool isSelected, bool occupyHighlight, bool managed, float width, float height) {
        SlotCardResult out;
        PushID(id);
        const ImVec2 p0 = GetCursorScreenPos();
        const bool pressed = InvisibleButton("##card", ImVec2(width, height));
        const bool hovered = IsItemHovered();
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
        if (occupyHighlight) {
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
        ImDrawListManager::PushClipRect(dl, p0, p1, true);
        ImDrawListManager::AddText(dl, ImVec2(p0.x + pad, p0.y + 5.f), U32(Muted), slotName);

        const float valueMaxW = width - pad * 2.f - (canClear ? 14.f : 0.f);
        const std::string shown = empty ? "Empty" : EllipsizeToWidth(value && *value ? value : "Empty", valueMaxW);
        ImDrawListManager::AddText(dl, ImVec2(p0.x + pad, p0.y + 22.f), empty ? U32(Muted) : U32(Text), shown.c_str());
        ImDrawListManager::PopClipRect(dl);

        if (canClear) {
            const char* clearLabel = "×";
            const ImVec2 cts = CalcTextSize(clearLabel);
            const ImVec2 clearPos{p0.x + width - pad - cts.x, p0.y + 4.f};
            const ImVec2 mouse = GetMousePos();
            const bool overClear = hovered && mouse.x >= clearPos.x - 4.f && mouse.x <= p0.x + width &&
                                   mouse.y >= p0.y && mouse.y <= p0.y + 20.f;
            ImDrawListManager::AddText(dl, clearPos, overClear ? U32(Danger) : U32(Muted), clearLabel);
            if (pressed && overClear) {
                out.clear = true;
            } else if (pressed) {
                out.selected = true;
            }
        } else if (pressed) {
            out.selected = true;
        }

        PopID();
        return out;
    }

    struct CatalogRowResult {
        bool clicked = false;
        bool hovered = false;
        bool toggleExpand = false;
    };

    inline CatalogRowResult CatalogRow(const char* id, const char* name, const char* meta, bool active, float width,
                                       float indent = 0.f) {
        CatalogRowResult out;
        PushID(id);
        const float height = 40.f;
        const ImVec2 p0 = GetCursorScreenPos();
        if (InvisibleButton("##row", ImVec2(width, height))) {
            out.clicked = true;
        }
        out.hovered = IsItemHovered();
        auto* dl = GetWindowDrawList();
        if (active || out.hovered) {
            const ImU32 bg = U32(active ? Selected : ImVec4(Selected.x, Selected.y, Selected.z, 0.45f));
            ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + width, p0.y + height), bg, 4.f, 0);
            if (active || out.hovered) {
                ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + 3.f, p0.y + height), U32(Accent), 2.f, 0);
            }
        }
        ImDrawListManager::AddRectFilled(dl, ImVec2(p0.x + 6.f, p0.y + height - 1.f), ImVec2(p0.x + width - 6.f, p0.y + height),
                                         U32(ImVec4(Border.x, Border.y, Border.z, 0.55f)), 0.f, 0);

        const float textX = p0.x + 10.f + indent;
        ImDrawListManager::PushClipRect(dl, p0, ImVec2(p0.x + width, p0.y + height), true);
        const std::string shown = EllipsizeToWidth(name && *name ? name : "?", width - 20.f - indent);
        ImDrawListManager::AddText(dl, ImVec2(textX, p0.y + 5.f), U32(Text), shown.c_str());
        if (meta && *meta) {
            const std::string metaShown = EllipsizeToWidth(meta, width - 20.f - indent);
            ImDrawListManager::AddText(dl, ImVec2(textX, p0.y + 21.f), U32(Muted), metaShown.c_str());
        }
        ImDrawListManager::PopClipRect(dl);
        PopID();
        return out;
    }

    // Collapsed family row: chevron toggles expand; body previews/selects the preferred variant.
    inline CatalogRowResult CatalogGroupRow(const char* id, const char* name, const char* meta, bool expanded,
                                            bool active, float width) {
        CatalogRowResult out;
        PushID(id);
        const float height = 40.f;
        const float chevronW = 22.f;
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
            const ImU32 bg = U32(active ? Selected : ImVec4(Selected.x, Selected.y, Selected.z, 0.45f));
            ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + width, p0.y + height), bg, 4.f, 0);
            ImDrawListManager::AddRectFilled(dl, p0, ImVec2(p0.x + 3.f, p0.y + height), U32(Accent), 2.f, 0);
        }
        ImDrawListManager::AddRectFilled(dl, ImVec2(p0.x + 6.f, p0.y + height - 1.f), ImVec2(p0.x + width - 6.f, p0.y + height),
                                         U32(ImVec4(Border.x, Border.y, Border.z, 0.55f)), 0.f, 0);

        const char* chevron = expanded ? "▾" : "▸";
        ImDrawListManager::AddText(dl, ImVec2(p0.x + 7.f, p0.y + 11.f), U32(chevronHover ? Accent : Muted), chevron);

        const float textX = p0.x + chevronW + 4.f;
        ImDrawListManager::PushClipRect(dl, p0, ImVec2(p0.x + width, p0.y + height), true);
        const std::string shown = EllipsizeToWidth(name && *name ? name : "?", width - chevronW - 16.f);
        ImDrawListManager::AddText(dl, ImVec2(textX, p0.y + 5.f), U32(Text), shown.c_str());
        if (meta && *meta) {
            const std::string metaShown = EllipsizeToWidth(meta, width - chevronW - 16.f);
            ImDrawListManager::AddText(dl, ImVec2(textX, p0.y + 21.f), U32(Muted), metaShown.c_str());
        }
        ImDrawListManager::PopClipRect(dl);

        SetCursorScreenPos(ImVec2(p0.x, p0.y + height));
        Dummy(ImVec2(width, 0));
        PopID();
        return out;
    }
}
