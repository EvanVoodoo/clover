#pragma once

#include "imgui/imgui.h"
#include <vector>
#include <string>

namespace clvr {

	namespace ImGuiHelpers
	{
        constexpr ImVec2 POPUP_WINDOW_SIZE = ImVec2(960, 540);
	}

	static void Tooltip(const char* text)
	{
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", text);
	}

    template <typename DrawContent>
    void ModalPopup(const char* name, bool& openRequest, ImVec2 size, DrawContent&& drawContent,
                    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize)
    {
        if (openRequest)
        {
            ImGui::OpenPopup(name);
            openRequest = false;
        }

        // These apply to the next Begin. If the popup isn't open, ImGui discards them.
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);

        if (ImGui::BeginPopupModal(name, nullptr, flags))
        {
            drawContent();
            ImGui::EndPopup();
        }
    }

    struct MultiSelectResult
    {
        int  focusedIndex = -1;    // last clicked / keyboard-focused item, -1 if none
        bool focusedSelected = false; // is that item currently selected?
    };

    template <typename GetLabelFn, typename InsertFn>
    MultiSelectResult MultiSelectList(
        int itemCount,
        ImGuiSelectionBasicStorage& selection,
        GetLabelFn&& getLabel,        // const char* (int index)
        InsertFn&& insert,    // void
        ImGuiMultiSelectFlags flags = ImGuiMultiSelectFlags_ClearOnEscape |
        ImGuiMultiSelectFlags_BoxSelect1d)
    {
        ImGuiMultiSelectIO* io = ImGui::BeginMultiSelect(flags, selection.Size, itemCount);
        selection.ApplyRequests(io);

        for (int n = 0; n < itemCount; n++)
        {
            const char* label = getLabel(n);          // call once
            const bool empty = (label == nullptr || label[0] == '\0');

            ImGui::PushID(n);
            ImGui::SetNextItemSelectionUserData(n);
            ImGui::Selectable(empty ? "(unnamed)" : label,
                              selection.Contains(static_cast<ImGuiID>(n)));
            ImGui::PopID();

			insert();
        }

        io = ImGui::EndMultiSelect();
        selection.ApplyRequests(io);

        MultiSelectResult result;
        if (io->NavIdItem >= 0 && io->NavIdItem < itemCount &&
            selection.Contains(static_cast<ImGuiID>(io->NavIdItem)))
        {
            result.focusedIndex = static_cast<int>(io->NavIdItem);
            result.focusedSelected = io->NavIdSelected;
        }
        return result;
    }

    // Returns the lowest selected index, or -1 if nothing is selected.
    inline int GetFirstSelectedIndex(ImGuiSelectionBasicStorage& selection)
    {
        void* it = nullptr;
        ImGuiID id = 0;
        return selection.GetNextSelectedItem(&it, &id) ? static_cast<int>(id) : -1;
    }

    // Calls onSelected(index) if there is a selection within [0, itemCount).
    template <typename OnSelectFn>
    bool ForFirstSelected(ImGuiSelectionBasicStorage& selection, int itemCount, OnSelectFn&& onSelected)
    {
        if (selection.Size <= 0)
            return false;

        const int index = GetFirstSelectedIndex(selection);
        if (index < 0 || index >= itemCount)
            return false;

        onSelected(index);
        return true;
    }

	// Loop over all selected items and call onSelected(index) for each.
	template <typename OnSelectFn>
	void ForAllSelected(ImGuiSelectionBasicStorage& selection, int itemCount, OnSelectFn&& onSelected)
	{
        void* it = nullptr;
        ImGuiID id = 0;
        while (selection.GetNextSelectedItem(&it, &id))
        {
            const int index = static_cast<int>(id);
            if (index >= 0 && index < itemCount)
            {
                onSelected(index);
            }
        }
	}

	// Returns a vector of all selected indices within [0, itemCount).
    inline std::vector<int> GetSelectedIndices(ImGuiSelectionBasicStorage& selection, int itemCount)
    {
        std::vector<int> result;
        result.reserve(selection.Size);
        ForAllSelected(selection, itemCount, [&](int i) { result.push_back(i); });
        return result;
    }

    template <typename InsertFn>
    inline void ToggleableWrapper(const bool enabled, InsertFn&& insertFn)
    {
        if (!enabled)
        {
            ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
        }

        insertFn();

        if (!enabled)
        {
            ImGui::PopStyleVar();
            ImGui::PopItemFlag();
        }
    }

	// Creates a disabled button that is visually distinct from a normal button.
    template <typename OnClickFn>
	inline void ToggleableButton(const char* label, const bool enabled, OnClickFn&& onClick, const ImVec2& size = ImVec2(0, 0))
	{
		if (!enabled)
		{
			ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
		}

		if (ImGui::Button(label, size))
		{
			onClick();
		}

        if (!enabled)
        {
		    ImGui::PopStyleVar();
		    ImGui::PopItemFlag();
        }
	}
};