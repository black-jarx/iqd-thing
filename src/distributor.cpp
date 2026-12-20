#include "distributor.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <random>
#include <sstream>
#include <vector>

namespace iqd {
namespace {

std::mt19937_64& rng() {
    static thread_local std::mt19937_64 engine{
        static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count())
    };
    return engine;
}

int64_t rand_int(int64_t min_val, int64_t max_val) {
    if (max_val <= min_val) return min_val;
    std::uniform_int_distribution<int64_t> dist(min_val, max_val);
    return dist(rng());
}

double rand_factor(double low, double high) {
    std::uniform_real_distribution<double> dist(low, high);
    return dist(rng());
}

void greedy_fill(
    int64_t& remaining,
    const std::array<bool, kDenomCount>& locked,
    std::array<int64_t, kDenomCount>& counts
) {
    for (std::size_t i = 0; i < kDenomCount; ++i) {
        if (locked[i]) continue;
        const int64_t val = kDenominations[i].value;
        if (remaining >= val) {
            const int64_t add = remaining / val;
            counts[i] += add;
            remaining -= add * val;
        }
    }
}

std::string below_1000_ar(int64_t n) {
    static constexpr const char* kOnes[20] = {
        "", "واحد", "اثنان", "ثلاثة", "أربعة", "خمسة", "ستة", "سبعة", "ثمانية", "تسعة", "عشرة",
        "أحد عشر", "اثنا عشر", "ثلاثة عشر", "أربعة عشر", "خمسة عشر", "ستة عشر", "سبعة عشر", "ثمانية عشر", "تسعة عشر"
    };
    static constexpr const char* kTens[10] = {
        "", "", "عشرون", "ثلاثون", "أربعون", "خمسون", "ستون", "سبعون", "ثمانون", "تسعون"
    };
    static constexpr const char* kHundreds[10] = {
        "", "مائة", "مائتان", "ثلاثمائة", "أربعمائة", "خمسمائة", "ستمائة", "سبعمائة", "ثمانمائة", "تسعمائة"
    };

    std::vector<std::string> parts;
    const int64_t h = n / 100;
    const int64_t rest = n % 100;

    if (h > 0 && h < 10) {
        parts.emplace_back(kHundreds[h]);
    }
    if (rest > 0) {
        if (rest < 20) {
            parts.emplace_back(kOnes[rest]);
        } else {
            const int64_t o = rest % 10;
            const int64_t t = rest / 10;
            if (o > 0) {
                parts.push_back(std::string(kOnes[o]) + " و" + kTens[t]);
            } else {
                parts.emplace_back(kTens[t]);
            }
        }
    }

    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += " و";
        out += parts[i];
    }
    return out;
}

} // namespace

std::string normalize_digits(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        const unsigned char b0 = static_cast<unsigned char>(input[i]);
        // UTF-8 Arabic-Indic digits: ٠ (U+0660) = D9 A0 .. ٩ (U+0669) = D9 A9
        if (b0 == 0xD9 && i + 1 < input.size()) {
            const unsigned char b1 = static_cast<unsigned char>(input[i + 1]);
            if (b1 >= 0xA0 && b1 <= 0xA9) {
                out.push_back(static_cast<char>('0' + (b1 - 0xA0)));
                ++i;
                continue;
            }
        }
        // UTF-8 Persian digits: ۰ (U+06F0) = DB B0 .. ۹ (U+06F9) = DB B9
        if (b0 == 0xDB && i + 1 < input.size()) {
            const unsigned char b1 = static_cast<unsigned char>(input[i + 1]);
            if (b1 >= 0xB0 && b1 <= 0xB9) {
                out.push_back(static_cast<char>('0' + (b1 - 0xB0)));
                ++i;
                continue;
            }
        }
        out.push_back(input[i]);
    }
    return out;
}

int64_t parse_amount(const std::string& input) {
    const std::string normalized = normalize_digits(input);
    int64_t value = 0;
    for (char c : normalized) {
        if (c >= '0' && c <= '9') {
            const int digit = c - '0';
            if (value > (kMaxAmount - digit) / 10) {
                return kMaxAmount;
            }
            value = value * 10 + digit;
        }
    }
    return value;
}

std::string format_number(int64_t value) {
    const bool negative = value < 0;
    const uint64_t abs_val = negative ? static_cast<uint64_t>(-(value + 1)) + 1ULL : static_cast<uint64_t>(value);
    const std::string digits = std::to_string(abs_val);

    std::string out;
    out.reserve(digits.size() + digits.size() / 3 + (negative ? 1 : 0));
    if (negative) out.push_back('-');

    const std::size_t n = digits.size();
    for (std::size_t i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) {
            out.push_back(',');
        }
        out.push_back(digits[i]);
    }
    return out;
}

std::string amount_to_arabic_words(int64_t amount) {
    if (amount <= 0) return "";

    struct Scale {
        int64_t val;
        const char* one;
        const char* two;
        const char* few;
        const char* many;
    };

    static constexpr std::array<Scale, 3> kScales{{
        {1'000'000'000LL, "مليار", "ملياران", "مليارات", "مليار"},
        {1'000'000LL,     "مليون", "مليونان", "ملايين",  "مليون"},
        {1'000LL,         "ألف",   "ألفان",   "آلاف",    "ألف"},
    }};

    std::vector<std::string> parts;
    int64_t rem = amount;

    for (const auto& s : kScales) {
        if (rem >= s.val) {
            const int64_t q = rem / s.val;
            rem %= s.val;
            if (q == 1) {
                parts.emplace_back(s.one);
            } else if (q == 2) {
                parts.emplace_back(s.two);
            } else if (q >= 3 && q <= 10) {
                parts.push_back(below_1000_ar(q) + " " + s.few);
            } else {
                parts.push_back(below_1000_ar(q) + " " + s.many);
            }
        }
    }

    if (rem > 0) {
        parts.push_back(below_1000_ar(rem));
    }

    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += " و";
        out += parts[i];
    }
    out += " دينار عراقي";
    return out;
}

DistributionResult compute_distribution(
    int64_t raw_amount,
    DistributionMode mode,
    const std::array<int64_t, kDenomCount>& current_counts,
    const std::array<bool, kDenomCount>& locked
) {
    DistributionResult result{};
    const int64_t clamped = std::clamp<int64_t>(raw_amount, 0, kMaxAmount);
    result.raw_amount = clamped;

    const int64_t rem250 = clamped % kMinUnit;
    if (rem250 != 0 && clamped > 0) {
        result.needs_rounding = true;
        result.target_amount = clamped - rem250;
        result.rounded_up_amount = std::min(result.target_amount + kMinUnit, kMaxAmount);
    } else {
        result.target_amount = clamped;
        result.rounded_up_amount = clamped;
    }

    result.words_ar = amount_to_arabic_words(result.target_amount);

    std::array<int64_t, kDenomCount> counts{};
    int64_t locked_sum = 0;
    bool has_unlocked = false;

    for (std::size_t i = 0; i < kDenomCount; ++i) {
        if (locked[i]) {
            counts[i] = std::max<int64_t>(0, current_counts[i]);
            locked_sum += counts[i] * kDenominations[i].value;
        } else {
            counts[i] = 0;
            has_unlocked = true;
        }
    }

    result.locked_sum = locked_sum;
    int64_t remaining = result.target_amount - locked_sum;
    result.locked_overflow = (remaining < 0);

    if (remaining > 0 && has_unlocked) {
        if (mode == DistributionMode::Greedy) {
            greedy_fill(remaining, locked, counts);
        } else if (mode == DistributionMode::SmallChange) {
            std::array<double, kDenomCount> weights{};
            double total_w = 0.0;
            for (std::size_t i = 0; i < kDenomCount; ++i) {
                if (locked[i]) continue;
                weights[i] = kDenominations[i].base_weight_small * rand_factor(0.8, 1.2);
                total_w += weights[i];
            }
            const int64_t snapshot = remaining;
            if (total_w > 0.0) {
                for (std::size_t i = 0; i < kDenomCount; ++i) {
                    if (locked[i]) continue;
                    const double alloc = static_cast<double>(snapshot) * (weights[i] / total_w);
                    const int64_t cnt = static_cast<int64_t>(std::floor(alloc / static_cast<double>(kDenominations[i].value)));
                    counts[i] += cnt;
                    remaining -= cnt * kDenominations[i].value;
                }
            }
            greedy_fill(remaining, locked, counts);
        } else {
            // Balanced smart mix
            const double scale_16m = std::min(1.0, static_cast<double>(remaining) / 16'000'000.0);
            const double scale_1m = std::min(1.0, static_cast<double>(remaining) / 1'000'000.0);

            // Indices: 0=50k, 1=25k, 2=10k, 3=5k, 4=1k, 5=500, 6=250
            if (!locked[5] && remaining >= 500) {
                const int64_t target = static_cast<int64_t>(std::floor(static_cast<double>(rand_int(20, 70)) * scale_1m));
                const int64_t cnt = std::min(target, remaining / 500);
                counts[5] += cnt;
                remaining -= cnt * 500;
            }
            if (!locked[6] && remaining >= 250) {
                const int64_t target = static_cast<int64_t>(std::floor(static_cast<double>(rand_int(30, 60)) * scale_1m));
                const int64_t cnt = std::min(target, remaining / 250);
                counts[6] += cnt;
                remaining -= cnt * 250;
            }
            if (!locked[4] && remaining >= 1000) {
                const int64_t target = static_cast<int64_t>(std::floor(static_cast<double>(rand_int(500, 700)) * scale_16m));
                const int64_t cnt = std::min(target, remaining / 1000);
                counts[4] += cnt;
                remaining -= cnt * 1000;
            }

            // Main units: 50k (0), 25k (1), 10k (2), 5k (3)
            std::array<double, 4> main_weights{};
            double total_main_w = 0.0;
            for (std::size_t i = 0; i < 4; ++i) {
                if (locked[i]) continue;
                main_weights[i] = kDenominations[i].base_weight_balanced * rand_factor(0.8, 1.2);
                total_main_w += main_weights[i];
            }
            if (total_main_w > 0.0 && remaining >= 5000) {
                const int64_t snapshot = remaining;
                for (std::size_t i = 0; i < 4; ++i) {
                    if (locked[i]) continue;
                    const double alloc = static_cast<double>(snapshot) * (main_weights[i] / total_main_w);
                    const int64_t cnt = static_cast<int64_t>(std::floor(alloc / static_cast<double>(kDenominations[i].value)));
                    counts[i] += cnt;
                    remaining -= cnt * kDenominations[i].value;
                }
            }

            greedy_fill(remaining, locked, counts);
        }
    }

    // Aggregate totals
    int64_t total_amount = 0;
    int64_t total_notes = 0;
    int64_t total_bundles = 0;
    int active = 0;

    for (std::size_t i = 0; i < kDenomCount; ++i) {
        const int64_t cnt = counts[i];
        const int64_t val = kDenominations[i].value;
        const int64_t sub = cnt * val;
        total_amount += sub;
        total_notes += cnt;
        total_bundles += cnt / kBundleSize;
        if (cnt > 0) ++active;

        result.rows[i] = DistributionRow{
            val,
            cnt,
            sub,
            cnt / kBundleSize,
            cnt % kBundleSize,
            0.0,
            locked[i]
        };
    }

    if (total_amount > 0) {
        for (auto& row : result.rows) {
            row.percentage = (static_cast<double>(row.subtotal) / static_cast<double>(total_amount)) * 100.0;
        }
    }

    result.total_amount = total_amount;
    result.total_notes = total_notes;
    result.total_bundles = total_bundles;
    result.active_denoms = active;
    result.unallocated = std::max<int64_t>(0, result.target_amount - total_amount);

    return result;
}

std::string build_summary_text(const DistributionResult& result) {
    std::ostringstream oss;
    oss << "تفاصيل توزيع المبلغ (د.ع):\n";
    for (std::size_t i = 0; i < kDenomCount; ++i) {
        const auto& row = result.rows[i];
        if (row.count <= 0) continue;
        oss << "• " << kDenominations[i].label << ": " << format_number(row.count) << " ورقة";
        if (row.full_bundles > 0) {
            oss << " [" << format_number(row.full_bundles) << " ربطة";
            if (row.loose_notes > 0) {
                oss << " + " << row.loose_notes;
            }
            oss << "]";
        }
        oss << " = " << format_number(row.subtotal) << " د.ع\n";
    }
    oss << "──────────\n";
    oss << "الإجمالي: " << format_number(result.total_amount) << " د.ع\n";
    oss << "عدد الأوراق: " << format_number(result.total_notes) << " ورقة\n";
    if (!result.words_ar.empty()) {
        oss << "كتابةً: " << result.words_ar;
    }
    return oss.str();
}

} // namespace iqd
