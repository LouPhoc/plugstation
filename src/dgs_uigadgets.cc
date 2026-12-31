#include "dgs_uigadgets.h"
#include "dgs_utility.h"
#include <imgui.h>
#include <SDL3/SDL.h>

SDL_JoystickID DGS::GamepadCombo(
    const char *label, SDL_JoystickID current,
    const SDL_JoystickID *pads, int count)
{
    SDL_JoystickID id;
    SDL_JoystickID chosen = 0;
    const char *default_name = "Unknown gamepad";
    const char *name;
    int i;

    name = current ? SDL_GetGamepadNameForID(current) : "No gamepad";

    if (ImGui::BeginCombo(label, name ? name : default_name))
    {
        for (i = 0; i < count; ++i)
        {
            id = pads[i];
            name = SDL_GetGamepadNameForID(id);
            ImGui::PushID(id);
            if (ImGui::Selectable(name ? name : default_name, current == id))
                chosen = id;
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    return chosen;
}

SEX::Output *DGS::SexOutputCombo(
    const char *label, SEX::Client *client,
    const SEX::Output_ID &current)
{
    SEX::Output *chosen = NULL;
    size_t count = client->num_outputs;
    SEX::Output *cur = client->find_output(current);

    if (ImGui::BeginCombo(
            label, cur ? cur->display_text : "No intimate device"))
    {
        size_t i;
        for (i = 0; i < count; ++i)
        {
            SEX::Output *out = &client->outputs[i];
            SEX::Output_ID out_id = out->make_id(client->server, client->connectionid);
            ImGui::PushID(out);
            if (ImGui::Selectable(out->display_text, out_id.equals(current)))
                chosen = out;
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    return chosen;
}

/* NOTE AI wrote this */
void DGS::MiniPlot(
    ImVec2 size,
    const float *buffer,
    size_t capacity,
    size_t head,
    size_t count,
    float low_y,
    float high_y,
    Optional<float> reference_y)
{
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 end(pos.x + size.x, pos.y + size.y);

    ImDrawList *draw = ImGui::GetWindowDrawList();

    // Background
    draw->AddRectFilled(pos, end, IM_COL32(30, 30, 30, 255));

    if (!buffer || capacity == 0 || count == 0 ||
        high_y <= low_y || size.x <= 0 || size.y <= 0)
    {
        draw->AddRect(pos, end, IM_COL32(100, 100, 100, 255));
        ImGui::Dummy(size);
        return;
    }

    head %= capacity;
    count = DGS::min(count, capacity);

    // Number of samples that fit in the available width.
    // One sample per horizontal pixel.
    const size_t visible = DGS::min(count, (size_t)size.x + 1);

    // Select the newest samples.
    const size_t start = (head + capacity - visible) % capacity;

    // Horizontal and vertical scaling.
    const float dx = size.x / float(visible > 1 ? visible - 1 : 1);
    const float scale = size.y / (high_y - low_y);

    draw->PushClipRect(pos, end, true);

    // Reference line
    if (reference_y.valid)
    {
        const float ry =
            pos.y + size.y - (reference_y.value - low_y) * scale;

        draw->AddLine(
            ImVec2(pos.x, ry),
            ImVec2(end.x, ry),
            IM_COL32(255, 180, 50, 255)
        );
    }

    // Sample curve
    ImVec2 prev;

    if (0)
    {
        for (size_t i = 0; i < visible; ++i)
        {
            const size_t index = (start + i) % capacity;

            ImVec2 p(
                pos.x + float(i) * dx,
                pos.y + size.y - (buffer[index] - low_y) * scale
                );

            if (i > 0)
            {
                draw->AddLine(
                    prev,
                    p,
                    IM_COL32(100, 200, 255, 255),
                    1.5f
                    );
            }

            prev = p;
        }
    }
    else
    {
        /* NOTE faster, but not thread safe */
        static ImVector<ImVec2> plot_points;
        plot_points.resize((int)visible);

        for (size_t i = 0; i < visible; ++i)
        {
            const size_t index = (start + i) % capacity;
            plot_points[static_cast<int>(i)] = ImVec2(
                pos.x + float(i) * dx,
                pos.y + size.y - (buffer[index] - low_y) * scale);
        }

        if (visible >= 2)
        {
            draw->AddPolyline(
                plot_points.Data,
                static_cast<int>(visible),
                IM_COL32(100, 200, 255, 255),
                ImDrawFlags_None,
                1.5f);
        }
    }

    draw->PopClipRect();

    // Border
    draw->AddRect(pos, end, IM_COL32(100, 100, 100, 255));

    ImGui::Dummy(size);
}

/* NOTE AI wrote this */
void DGS::DiamondPlot(
    const char *label,
    float north, float south,
    float west, float east,
    const char *north_text, const char *south_text,
    const char *west_text, const char *east_text,
    float size)
{
    ImGui::PushID(label);

    // Widget layout
    const float labelOffset = 20.0f;
    const float radius = size * 0.5f;

    ImVec2 widgetSize(
        size + labelOffset * 2.0f,
        size + labelOffset * 2.0f
    );

    ImVec2 pos = ImGui::GetCursorScreenPos();

    // Reserve space in the layout
    ImGui::Dummy(widgetSize);

    // Diamond center
    ImVec2 center(
        pos.x + widgetSize.x * 0.5f,
        pos.y + widgetSize.y * 0.5f
    );

    north = clamp(north, 0.0f, 1.0f);
    south = clamp(south, 0.0f, 1.0f);
    west  = clamp(west,  0.0f, 1.0f);
    east  = clamp(east,  0.0f, 1.0f);

    const float cx = center.x;
    const float cy = center.y;

    const ImVec2 N(cx, cy - radius);
    const ImVec2 E(cx + radius, cy);
    const ImVec2 S(cx, cy + radius);
    const ImVec2 W(cx - radius, cy);

    ImDrawList *draw = ImGui::GetWindowDrawList();

    const ImU32 gridColor =
        IM_COL32(130, 130, 130, 100);
    const ImU32 axisColor =
        IM_COL32(150, 150, 150, 160);
    const ImU32 plotColor =
        IM_COL32(80, 160, 240, 100);
    const ImU32 lineColor =
        IM_COL32(80, 160, 240, 255);
    const ImU32 labelColor =
        ImGui::GetColorU32(ImGuiCol_Text);

    // 25%, 50%, 75%, 100% grid
    for (int i = 1; i <= 4; ++i)
    {
        float t = i * 0.25f;

        ImVec2 points[] = {
            lerp(center, N, t),
            lerp(center, E, t),
            lerp(center, S, t),
            lerp(center, W, t)
        };

        draw->AddPolyline(
            points, 4,
            gridColor,
            ImDrawFlags_Closed,
            1.0f
        );
    }

    // Axes
    draw->AddLine(N, S, axisColor);
    draw->AddLine(W, E, axisColor);

    // Data polygon
    ImVec2 points[] = {
        lerp(center, N, north),
        lerp(center, E, east),
        lerp(center, S, south),
        lerp(center, W, west)
    };

    draw->AddConvexPolyFilled(
        points, 4, plotColor
    );

    draw->AddPolyline(
        points, 4, lineColor,
        ImDrawFlags_Closed, 2.0f
    );

    for (const ImVec2& p : points)
        draw->AddCircleFilled(p, 4.0f, lineColor);

    // Endpoint labels
    auto AddCenteredLabel = [&](const char* text,
                                ImVec2 p)
    {
        ImVec2 textSize = ImGui::CalcTextSize(text);

        draw->AddText(
            ImVec2(
                p.x - textSize.x * 0.5f,
                p.y - textSize.y * 0.5f
            ),
            labelColor,
            text
        );
    };

    const float offset = 12.0f;

    AddCenteredLabel(north_text,
        ImVec2(cx, cy - radius - offset));

    AddCenteredLabel(south_text,
        ImVec2(cx, cy + radius + offset));

    AddCenteredLabel(west_text,
        ImVec2(cx - radius - offset, cy));

    AddCenteredLabel(east_text,
        ImVec2(cx + radius + offset, cy));

    ImGui::PopID();
}

/* NOTE AI wrote this */
bool DGS::CurvePreview(const char *id, float curve, float limit, ImVec2 size)
{
    ImGui::PushID(id);

    ImGui::InvisibleButton("##plot", size);

    ImVec2 pos = ImGui::GetItemRectMin();
    ImVec2 sz = ImGui::GetItemRectSize();

    ImDrawList* draw = ImGui::GetWindowDrawList();

    draw->AddRectFilled(
        pos, ImVec2(pos.x + sz.x, pos.y + sz.y),
        ImGui::GetColorU32(ImGuiCol_FrameBg),
        ImGui::GetStyle().FrameRounding);

    constexpr int segments = 64;
    ImVec2 points[segments + 1];

    for (int i = 0; i <= segments; ++i)
    {
        float x = float(i) / segments;
        float y = min(limit, (float)remap0to1(curve, x));

        points[i] = ImVec2(
            pos.x + x * sz.x,
            pos.y + (1.0f - y) * sz.y);
    }

    draw->PushClipRect(pos, pos + sz, true);

    draw->AddPolyline(
        points, segments + 1,
        ImGui::GetColorU32(ImGuiCol_PlotLines),
        ImDrawFlags_None, 2.0f);

    draw->PopClipRect();

    draw->AddRect(
        pos, pos + sz,
        IM_COL32(100, 100, 100, 255),
        ImGui::GetStyle().FrameRounding);

    bool hovered = ImGui::IsItemHovered();

    ImGui::PopID();
    return hovered;
}

/* NOTE AI wrote this */
void DGS::StatusLed(const char *label, LedStatus status, float radius)
{
    ImGui::AlignTextToFramePadding();

    const float height = ImGui::GetFrameHeight();
    const float diameter = radius * 2.0f;

    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 center(pos.x + radius, pos.y + height * 0.5f);

    ImU32 color;

    switch (status)
    {
        case LedStatus::On:      color = IM_COL32(60, 210, 80, 255); break;
        case LedStatus::Warning: color = IM_COL32(240, 180, 40, 255); break;
        case LedStatus::Error:   color = IM_COL32(230, 55, 55, 255); break;
        default:                 color = IM_COL32(75, 75, 75, 255); break;
    }

    ImDrawList *draw = ImGui::GetWindowDrawList();

    draw->AddCircleFilled(center, radius, color);
    draw->AddCircle(center, radius, IM_COL32(0, 0, 0, 100));

    ImGui::Dummy(ImVec2(diameter + 4.0f, height));

    if (label && label[0])
    {
        ImGui::SameLine();
        ImGui::TextUnformatted(label);
    }
}

void DGS::VSeparator()
{
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = ImGui::GetContentRegionAvail().y;
    ImGui::GetWindowDrawList()->AddLineV(
        p.x, p.y, p.y + h, ImGui::GetColorU32(ImGuiCol_Separator));
    ImGui::Dummy(ImVec2(1.0f, h));
}
