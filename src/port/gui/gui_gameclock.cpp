#include <nitro.h>
#include <simulator/sim.h>
#include <simulator/sim_gui.hpp>
#include <simulator/imgui/imgui.hpp>

#include "sim_gui_prj.hpp"

#include "port/visuals/field_visuals.h"
extern "C" {
#include "rtc.h"
}

#include <algorithm>

namespace SIM::GUI {

static void ClockFields(const char *label, const char *help, int (&values)[3], const int (&min)[3], const int (&max)[3])
{
    const ImGuiStyle &style = ImGui::GetStyle();
    const float extra = ImGui::CalcTextSize("00").x; // The year has two more digits.
    ImGui::PushID(label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(0, style.ItemSpacing.x * 2);
    const float width = (ImGui::GetContentRegionAvail().x - 2 * style.ItemSpacing.x - extra) / 3;
    for (int i = 0; i < 3; i++) {
        if (i != 0) ImGui::SameLine();
        ImGui::PushID(i);
        ImGui::SetNextItemWidth(width + (i == 0 ? extra : 0));
        ImGui::InputInt("##Value", &values[i], 1, 5);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", help);
        ImGui::PopID();
        values[i] = std::clamp(values[i], min[i], max[i]);
    }
    ImGui::PopID();
}

void GameClockContents()
{
    static int day[3], hour[3];
    static bool filled;
    RTCDate date;
    RTCTime time;
    GetCurrentDateTime(&date, &time);
    if (!filled) {
        filled = true;
        day[0] = 2000 + date.year, day[1] = date.month, day[2] = date.day;
        hour[0] = time.hour, hour[1] = time.minute, hour[2] = time.second;
    }
    ImGui::Text("Now %04d-%02d-%02d %02d:%02d:%02d (%s)", 2000 + (int)date.year, (int)date.month, (int)date.day, (int)time.hour, (int)time.minute,
        (int)time.second, GameClock_IsReal() ? "real time" : GameClock_IsStopped() ? "stopped" : "changed");
    static const int monthDays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    ClockFields("Date", "Year, month, day", day, { 2000, 1, 1 }, { 2099, 12, 31 });
    day[2] = std::min(day[2], monthDays[day[1] - 1] + (day[1] == 2 && IsLeapYear(day[0]) ? 1 : 0));
    ClockFields("Time", "Hour, minute, second", hour, { 0, 0, 0 }, { 23, 59, 59 });
    if (ImGui::Button("Set clock")) {
        date.year = day[0] - 2000, date.month = day[1], date.day = day[2];
        time.hour = hour[0], time.minute = hour[1], time.second = hour[2];
        GameClock_Set(&date, &time);
        FieldVisuals_ResetTimePreview();
    }
    ImGui::SameLine();
    if (ImGui::Button("Use real clock")) {
        GameClock_UseReal();
        filled = false;
    }
    ImGui::SameLine();
    bool stopped = GameClock_IsStopped();
    if (ImGui::Checkbox("Stop the clock", &stopped)) GameClock_Stop(stopped);
    ImGui::TextWrapped("Everything in the game follows it until you quit. Going to a later day brings that day's events, and berries grow; "
        "the save keeps them. Resume game logic if paused to see the change.");
}
}
