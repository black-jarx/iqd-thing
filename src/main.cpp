#include "appwindow.h"
#include "distributor.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

inline slint::SharedString sstr(const std::string& s) {
    return slint::SharedString(s);
}

inline slint::SharedString sstr(const char* s) {
    return slint::SharedString(s);
}

bool copy_utf8_to_clipboard(const std::string& utf8_text) {
#ifdef _WIN32
    if (!OpenClipboard(nullptr)) return false;
    EmptyClipboard();

    const int wide_len = MultiByteToWideChar(CP_UTF8, 0, utf8_text.c_str(), -1, nullptr, 0);
    if (wide_len <= 0) {
        CloseClipboard();
        return false;
    }

    HGLOBAL h_mem = GlobalAlloc(GMEM_MOVEABLE, static_cast<std::size_t>(wide_len) * sizeof(wchar_t));
    if (!h_mem) {
        CloseClipboard();
        return false;
    }

    void* ptr = GlobalLock(h_mem);
    if (!ptr) {
        GlobalFree(h_mem);
        CloseClipboard();
        return false;
    }

    MultiByteToWideChar(CP_UTF8, 0, utf8_text.c_str(), -1, static_cast<LPWSTR>(ptr), wide_len);
    GlobalUnlock(h_mem);

    const bool ok = (SetClipboardData(CF_UNICODETEXT, h_mem) != nullptr);
    if (!ok) {
        GlobalFree(h_mem);
    }
    CloseClipboard();
    return ok;
#else
    (void)utf8_text;
    return false;
#endif
}

struct DenomVisual {
    uint32_t badge_bg_light;
    uint32_t badge_fg_light;
    uint32_t badge_border_light;
    uint32_t badge_bg_dark;
    uint32_t badge_fg_dark;
    uint32_t badge_border_dark;
    uint32_t accent;
};

constexpr std::array<DenomVisual, iqd::kDenomCount> kVisuals{{
    // 50k Purple
    {0xF3E8FFFF, 0x7E22CEFF, 0xD8B4FEFF, 0x581C8755, 0xD8B4FEFF, 0xA855F766, 0xA855F7FF},
    // 25k Teal
    {0xCCFBF1FF, 0x0F766EFF, 0x5EEAD4FF, 0x115E5955, 0x5EEAD4FF, 0x14B8A666, 0x14B8A6FF},
    // 10k Blue
    {0xDBEAFEFF, 0x1D4ED8FF, 0x93C5FDFF, 0x1E3A8A55, 0x93C5FDFF, 0x3B82F666, 0x3B82F6FF},
    // 5k Rose
    {0xFFE4E6FF, 0xBE123CFF, 0xFDA4AFFF, 0x88133755, 0xFDA4AFFF, 0xF43F5E66, 0xF43F5EFF},
    // 1k Amber
    {0xFEF3C7FF, 0xB45309FF, 0xFCD34DFF, 0x78350F55, 0xFCD34DFF, 0xF59E0B66, 0xF59E0BFF},
    // 500 Emerald
    {0xD1FAE5FF, 0x047857FF, 0x6EE7B7FF, 0x064E3B55, 0x6EE7B7FF, 0x10B98166, 0x10B981FF},
    // 250 Slate
    {0xF1F5F9FF, 0x334155FF, 0xCBD5E1FF, 0x33415555, 0xCBD5E1FF, 0x64748B66, 0x64748BFF},
}};

slint::Color rgba(uint32_t hex) {
    return slint::Color::from_argb_uint8(
        static_cast<uint8_t>(hex & 0xFF),
        static_cast<uint8_t>((hex >> 24) & 0xFF),
        static_cast<uint8_t>((hex >> 16) & 0xFF),
        static_cast<uint8_t>((hex >> 8) & 0xFF)
    );
}

std::string format_percent(double pct) {
    if (pct <= 0.0) return "";
    if (pct < 0.1) return "<0.1%";
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << pct << "%";
    return oss.str();
}

const char* mode_description(iqd::DistributionMode mode) {
    switch (mode) {
        case iqd::DistributionMode::Greedy:
            return "يستخدم أكبر الفئات الممكنة أولاً لتقليل عدد الأوراق النقدية إلى الحد الأدنى.";
        case iqd::DistributionMode::SmallChange:
            return "يركّز على فئات 10,000 و5,000 و1,000 والصغرى، مناسب للمحلات والصرف اليومي.";
        default:
            return "توزيع واقعي يمزج الفئات الكبيرة مع كمية مناسبة من الفئات المتوسطة والصغيرة.";
    }
}

const char* mode_button_label(iqd::DistributionMode mode) {
    switch (mode) {
        case iqd::DistributionMode::Greedy:
            return "تطبيق أقل أوراق";
        case iqd::DistributionMode::SmallChange:
            return "توليد مزيج فكة جديد";
        default:
            return "إعادة توزيع عشوائي";
    }
}

struct AppState {
    int64_t raw_amount = 16'000'000;
    iqd::DistributionMode mode = iqd::DistributionMode::Balanced;
    std::array<int64_t, iqd::kDenomCount> counts{};
    std::array<bool, iqd::kDenomCount> locked{};
    iqd::DistributionResult last_result{};
    bool dark_mode = false;
    std::shared_ptr<slint::VectorModel<DenomRow>> row_model;
    slint::Timer toast_timer;
};

DenomRow make_row(std::size_t i, const iqd::DistributionRow& r, bool dark_mode, const slint::SharedString& count_text_override, bool use_override) {
    std::string bundle_str;
    if (r.full_bundles > 0) {
        bundle_str = iqd::format_number(r.full_bundles) + " ربطة";
        if (r.loose_notes > 0) {
            bundle_str += " + " + std::to_string(r.loose_notes);
        }
    } else if (r.count > 0) {
        bundle_str = std::to_string(r.loose_notes) + " ورقة";
    } else {
        bundle_str = "—";
    }

    const auto& vis = kVisuals[i];
    DenomRow row{};
    row.index = static_cast<int>(i);
    row.label = sstr(iqd::kDenominations[i].label);
    row.count_text = use_override ? count_text_override : sstr(std::to_string(r.count));
    row.bundle_text = sstr(bundle_str);
    row.subtotal_text = sstr(iqd::format_number(r.subtotal) + " د.ع");
    row.percent_text = sstr(format_percent(r.percentage));
    row.bar_ratio = static_cast<float>(r.percentage > 0.0 ? r.percentage : 0.0);
    row.locked = r.locked;
    row.is_zero = (r.count == 0);
    row.badge_bg = rgba(dark_mode ? vis.badge_bg_dark : vis.badge_bg_light);
    row.badge_fg = rgba(dark_mode ? vis.badge_fg_dark : vis.badge_fg_light);
    row.badge_border = rgba(dark_mode ? vis.badge_border_dark : vis.badge_border_light);
    row.accent = rgba(vis.accent);
    return row;
}

// Updates rows IN-PLACE on the persistent VectorModel so LineEdit focus & cursor are preserved.
// If edit_row_idx >= 0, that row keeps its exact raw text while the user is typing.
void sync_ui(
    const slint::ComponentHandle<AppWindow>& ui,
    AppState& state,
    int edit_row_idx = -1,
    const slint::SharedString& edit_row_text = {}
) {
    state.last_result = iqd::compute_distribution(
        state.raw_amount,
        state.mode,
        state.counts,
        state.locked
    );

    const auto& res = state.last_result;
    bool has_locks = false;

    for (std::size_t i = 0; i < iqd::kDenomCount; ++i) {
        const auto& r = res.rows[i];
        state.counts[i] = r.count;
        if (r.locked) has_locks = true;

        const bool keep_text = (static_cast<int>(i) == edit_row_idx);
        const DenomRow row = make_row(i, r, state.dark_mode, edit_row_text, keep_text);
        if (state.row_model->row_count() < iqd::kDenomCount) {
            state.row_model->push_back(row);
        } else {
            state.row_model->set_row_data(i, row);
        }
    }

    ui->set_formatted_preview(sstr(iqd::format_number(res.raw_amount) + " د.ع"));
    ui->set_active_preset(static_cast<int>(std::clamp<int64_t>(res.raw_amount, 0, 2'000'000'000)));
    ui->set_mode_index(static_cast<int>(state.mode));
    ui->set_mode_description(sstr(mode_description(state.mode)));
    ui->set_calc_button_label(sstr(mode_button_label(state.mode)));
    ui->set_amount_words(sstr(res.words_ar));
    ui->set_has_locks(has_locks);

    ui->set_needs_rounding(res.needs_rounding);
    if (res.needs_rounding) {
        ui->set_alert_text(sstr(
            "المبلغ " + iqd::format_number(res.raw_amount) + " د.ع لا ينقسم على 250. يُوزَّع حالياً " +
            iqd::format_number(res.target_amount) + " د.ع."
        ));
        ui->set_round_down_label(sstr("اعتماد " + iqd::format_number(res.target_amount)));
        ui->set_round_up_label(sstr("تقريب إلى " + iqd::format_number(res.rounded_up_amount)));
    }

    ui->set_locked_overflow(res.locked_overflow);
    if (res.locked_overflow) {
        ui->set_locked_overflow_text(sstr(
            "تنبيه: مجموع الفئات المثبّتة (" + iqd::format_number(res.locked_sum) +
            " د.ع) أكبر من المبلغ الإجمالي (" + iqd::format_number(res.target_amount) + " د.ع)."
        ));
    }

    ui->set_total_amount_text(sstr(iqd::format_number(res.total_amount) + " د.ع"));
    ui->set_total_notes_text(sstr(iqd::format_number(res.total_notes)));
    ui->set_total_bundles_text(sstr(iqd::format_number(res.total_bundles)));
    ui->set_active_denoms_text(sstr(std::to_string(res.active_denoms) + " فئات مستخدمة"));

    if (res.unallocated > 0 && res.target_amount > 0) {
        ui->set_unallocated_text(sstr("متبقي غير موزّع: " + iqd::format_number(res.unallocated) + " د.ع"));
    } else {
        ui->set_unallocated_text(sstr(""));
    }
}

void show_toast(const slint::ComponentHandle<AppWindow>& ui, AppState& state, const std::string& msg) {
    ui->set_toast_text(sstr(msg));
    ui->set_toast_visible(true);
    state.toast_timer.start(
        slint::TimerMode::SingleShot,
        std::chrono::milliseconds(2200),
        [ui_weak = slint::ComponentWeakHandle<AppWindow>(ui)]() {
            if (auto locked_ui = ui_weak.lock()) {
                (*locked_ui)->set_toast_visible(false);
            }
        }
    );
}

} // namespace

int main() {
    auto ui = AppWindow::create();
    auto state = std::make_shared<AppState>();
    state->row_model = std::make_shared<slint::VectorModel<DenomRow>>();
    ui->set_rows(state->row_model);

    ui->set_amount_input(sstr(iqd::format_number(state->raw_amount)));
    sync_ui(ui, *state);

    // Do NOT rewrite amount_input while the user is typing so cursor placement stays exact.
    // Formatted commas appear live in formatted_preview, and amount_input formats on Enter / Preset / Button.
    ui->on_amount_edited([ui, state](const slint::SharedString& text) {
        const std::string raw_str(text);
        state->raw_amount = raw_str.empty() ? 0 : iqd::parse_amount(raw_str);
        sync_ui(ui, *state);
    });

    ui->on_amount_accepted([ui, state]() {
        if (state->raw_amount > 0) {
            ui->set_amount_input(sstr(iqd::format_number(state->raw_amount)));
        } else {
            ui->set_amount_input(sstr(""));
        }
        sync_ui(ui, *state);
    });

    ui->on_calculate_clicked([ui, state]() {
        if (state->raw_amount > 0) {
            ui->set_amount_input(sstr(iqd::format_number(state->raw_amount)));
        }
        sync_ui(ui, *state);
    });

    ui->on_clear_clicked([ui, state]() {
        state->locked.fill(false);
        state->counts.fill(0);
        state->raw_amount = 0;
        ui->set_amount_input(sstr(""));
        sync_ui(ui, *state);
    });

    ui->on_preset_selected([ui, state](int amt) {
        state->raw_amount = static_cast<int64_t>(amt);
        ui->set_amount_input(sstr(iqd::format_number(state->raw_amount)));
        sync_ui(ui, *state);
    });

    ui->on_mode_selected([ui, state](int idx) {
        if (idx >= 0 && idx <= 2) {
            state->mode = static_cast<iqd::DistributionMode>(idx);
            sync_ui(ui, *state);
        }
    });

    ui->on_round_down_clicked([ui, state]() {
        state->raw_amount = state->last_result.target_amount;
        ui->set_amount_input(sstr(iqd::format_number(state->raw_amount)));
        sync_ui(ui, *state);
    });

    ui->on_round_up_clicked([ui, state]() {
        state->raw_amount = state->last_result.rounded_up_amount;
        ui->set_amount_input(sstr(iqd::format_number(state->raw_amount)));
        sync_ui(ui, *state);
    });

    ui->on_toggle_lock([ui, state](int idx) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < iqd::kDenomCount) {
            state->locked[idx] = !state->locked[idx];
            sync_ui(ui, *state);
        }
    });

    ui->on_inc_denom([ui, state](int idx) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < iqd::kDenomCount) {
            state->counts[idx] += 1;
            state->locked[idx] = true;
            sync_ui(ui, *state);
        }
    });

    ui->on_dec_denom([ui, state](int idx) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < iqd::kDenomCount) {
            state->counts[idx] = std::max<int64_t>(0, state->counts[idx] - 1);
            state->locked[idx] = true;
            sync_ui(ui, *state);
        }
    });

    // Preserve the raw text of the edited denomination row while typing (prevents cursor jumping).
    ui->on_set_denom_count([ui, state](int idx, const slint::SharedString& val) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < iqd::kDenomCount) {
            state->counts[idx] = iqd::parse_amount(std::string(val));
            state->locked[idx] = true;
            sync_ui(ui, *state, idx, val);
        }
    });

    // Normalize the text on Enter.
    ui->on_commit_denom_count([ui, state](int idx, const slint::SharedString& val) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < iqd::kDenomCount) {
            state->counts[idx] = iqd::parse_amount(std::string(val));
            state->locked[idx] = true;
            sync_ui(ui, *state);
        }
    });

    ui->on_unlock_all_clicked([ui, state]() {
        state->locked.fill(false);
        sync_ui(ui, *state);
        show_toast(ui, *state, "تم فك قفل جميع الفئات");
    });

    ui->on_copy_summary_clicked([ui, state]() {
        const std::string summary = iqd::build_summary_text(state->last_result);
        if (copy_utf8_to_clipboard(summary)) {
            show_toast(ui, *state, "تم نسخ تفاصيل التوزيع");
        } else {
            show_toast(ui, *state, "تعذّر النسخ إلى الحافظة");
        }
    });

    ui->on_toggle_theme_clicked([ui, state]() {
        state->dark_mode = !state->dark_mode;
        ui->set_dark_mode(state->dark_mode);
        sync_ui(ui, *state);
    });

    ui->run();
    return 0;
}
