#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace iqd {

inline constexpr int64_t kMinUnit = 250;
inline constexpr int64_t kBundleSize = 100;
inline constexpr int64_t kMaxAmount = 100'000'000'000LL; // 100 billion IQD
inline constexpr std::size_t kDenomCount = 7;

enum class DistributionMode {
    Balanced = 0,
    Greedy = 1,
    SmallChange = 2
};

struct Denomination {
    int64_t value;
    const char* label;
    double base_weight_balanced;
    double base_weight_small;
};

inline constexpr std::array<Denomination, kDenomCount> kDenominations{{
    {50000, "50,000", 1.0, 0.25},
    {25000, "25,000", 1.8, 0.60},
    {10000, "10,000", 4.5, 3.50},
    {5000,  "5,000",  5.5, 5.00},
    {1000,  "1,000",  0.0, 4.50},
    {500,   "500",    0.0, 1.50},
    {250,   "250",    0.0, 1.00},
}};

struct DistributionRow {
    int64_t value = 0;
    int64_t count = 0;
    int64_t subtotal = 0;
    int64_t full_bundles = 0;
    int64_t loose_notes = 0;
    double percentage = 0.0;
    bool locked = false;
};

struct DistributionResult {
    int64_t raw_amount = 0;
    int64_t target_amount = 0; // Rounded down to nearest 250 IQD
    int64_t rounded_up_amount = 0;
    bool needs_rounding = false;

    int64_t total_amount = 0;
    int64_t total_notes = 0;
    int64_t total_bundles = 0;
    int64_t unallocated = 0;
    int64_t locked_sum = 0;
    bool locked_overflow = false;
    int active_denoms = 0;

    std::string words_ar;
    std::array<DistributionRow, kDenomCount> rows{};
};

// Converts UTF-8 Arabic-Indic (٠-٩) and Persian (۰-۹) digits to ASCII '0'-'9'.
std::string normalize_digits(const std::string& input);

// Extracts digits from user input (supports commas and Arabic-Indic digits) and caps at kMaxAmount.
int64_t parse_amount(const std::string& input);

// Formats a non-negative integer with thousands separators, e.g. 16000000 -> "16,000,000".
std::string format_number(int64_t value);

// Converts a positive IQD amount to Arabic words (تفقيط).
std::string amount_to_arabic_words(int64_t amount);

// Computes the distribution respecting mode and locked denomination counts.
DistributionResult compute_distribution(
    int64_t raw_amount,
    DistributionMode mode,
    const std::array<int64_t, kDenomCount>& current_counts,
    const std::array<bool, kDenomCount>& locked
);

// Builds a formatted Arabic plain-text summary suitable for clipboard sharing.
std::string build_summary_text(const DistributionResult& result);

} // namespace iqd
