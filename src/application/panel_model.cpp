#include "application/panel_model.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <locale>
#include <sstream>

namespace tc {

namespace {

double sliderStep(SettingRow row) {
    return row == SettingRow::MaxSpeed ? 0.5 : 0.1;
}

double sliderMax(SettingRow row) {
    return row == SettingRow::MaxSpeed ? kSpeedSliderMaxKmh : kAttachSliderMaxM;
}

double toStep(double value, double step) {
    return std::round(value / step) * step;
}

} // namespace

PanelSettings adjustSetting(PanelSettings s, SettingRow row, int steps) {
    if (steps == 0) return s;
    if (row == SettingRow::RequireStopped) {
        s.requireStopped = steps > 0;
        return s;
    }
    double &value = row == SettingRow::MaxSpeed ? s.maxSpeedKmh : s.maxAttachDistanceM;
    // Um valor do .ini acima da faixa do controle so desce a partir dele.
    const double high = std::max(sliderMax(row), value);
    value = std::clamp(toStep(value + steps * sliderStep(row), sliderStep(row)), 0.0, high);
    return s;
}

double sliderValue(SettingRow row, double fraction) {
    return toStep(std::clamp(fraction, 0.0, 1.0) * sliderMax(row), sliderStep(row));
}

int stepSelection(int current, int step, int count) {
    return count <= 0 ? 0 : std::clamp(current + step, 0, count - 1);
}

bool isInGameMode(const std::string &mode) {
    std::string lower;
    for (char c : mode) {
        if (!std::isspace(static_cast<unsigned char>(c)))
            lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return lower != "external";
}

std::vector<JointRow> jointRows(const PanelSnapshot &state) {
    std::vector<Joint> joints = state.combination.joints;
    if (joints.empty()) {
        Joint truck; // o engate nativo pega o reboque que estiver atras
        truck.coupled = false;
        joints.push_back(truck);
    }
    std::vector<JointRow> rows;
    rows.reserve(joints.size());
    for (std::size_t i = 0; i < joints.size(); ++i) {
        JointRow row;
        row.joint = joints[i];
        row.selected = static_cast<int>(i) == state.selectedJoint;
        row.available = row.joint.index == 0 ? state.inputReady && state.inputActive : state.memoryReady;
        row.action =
            std::string(row.joint.coupled ? "desengatar " : "engatar ") + std::to_string(row.joint.index);
        rows.push_back(row);
    }
    return rows;
}

PanelSettings clampSettings(PanelSettings s) {
    s.maxSpeedKmh = std::clamp(s.maxSpeedKmh, 0.0, kMaxSpeedLimitKmh);
    s.maxAttachDistanceM = std::clamp(s.maxAttachDistanceM, 0.0, kMaxAttachLimitM);
    return s;
}

std::string formatSetting(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic()); // o .ini usa ponto, seja qual for o idioma do Windows
    out.precision(3);
    out << value;
    return out.str();
}

void SettingsDraft::sync(const PanelSettings &applied, unsigned long long nowMs) {
    if (dirty_) return;
    if (waiting_ && value_ != applied && nowMs - savedAtMs_ < kConfirmMs) return;
    waiting_ = false;
    value_ = applied;
}

void SettingsDraft::edit(const PanelSettings &changed) {
    value_ = changed;
    dirty_ = true;
}

PanelSettings SettingsDraft::save(unsigned long long nowMs) {
    dirty_ = false;
    waiting_ = true;
    savedAtMs_ = nowMs;
    return value_;
}

bool canSaveSettings(const PanelSnapshot &state, const SettingsDraft &draft) {
    return state.settingsLoaded && draft.dirty();
}

} // namespace tc
