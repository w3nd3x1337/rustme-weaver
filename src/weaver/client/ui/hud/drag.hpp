#pragma once

#include "imgui.h"

namespace weaver::hud {

struct HudDrag {
    bool update(const ImVec2& p0, const ImVec2& p1, bool canDrag, float dpi, ImVec2& posPx) {
        if (!canDrag) {
            if(owner==this)owner=nullptr;
            dragging = false;
            return false;
        }
        if (!(dpi >= 0.5f && dpi <= 4.0f)) dpi = 1.0f;
        ImGuiIO& io = ImGui::GetIO();
        if(!ImGui::IsMouseDown(ImGuiMouseButton_Left))owner=nullptr;
        if(owner&&owner!=this)return false;
        const ImVec2 m = io.MousePos;
        if (!dragging) {
            const bool hover = m.x >= p0.x && m.y >= p0.y && m.x < p1.x && m.y < p1.y;
            if(hover)ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
            if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                dragging = true;
                owner=this;
                grab = ImVec2(m.x - p0.x, m.y - p0.y);
            }
            return false;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            dragging = false;
            return false;
        }
        ImVec2 np((m.x - grab.x) / dpi, (m.y - grab.y) / dpi);
        if (np.x < 0.0f) np.x = 0.0f;
        if (np.y < 0.0f) np.y = 0.0f;
        if (const ImGuiViewport* vp = ImGui::GetMainViewport()) {
            const float maxX = (vp->Size.x>p1.x-p0.x?vp->Size.x-(p1.x-p0.x):0.f)/dpi;
            const float maxY = (vp->Size.y>p1.y-p0.y?vp->Size.y-(p1.y-p0.y):0.f)/dpi;
            if (np.x > maxX) np.x = maxX;
            if (np.y > maxY) np.y = maxY;
        }
        posPx = np;
        return true;
    }

private:
    inline static const HudDrag* owner=nullptr;
    bool dragging = false;
    ImVec2 grab{ 0.0f, 0.0f };
};

}
