#pragma once

#include "label.hpp"
#include "text_box.hpp"
#include "unit_box.hpp"

#include <chrono>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace qui {

    // Fixed-width fields, 24-hour clock. zzz is a signed UTC offset (+02:00).
    struct DateTimeFormat {
        static constexpr std::string_view default_pattern = "yyyy-MM-dd hh:mm";
        explicit DateTimeFormat(std::string_view pattern = default_pattern) {
            while (!pattern.empty()) {
                const char ch = pattern.front();
                if (std::string_view("yMdhmsz").find(ch) == std::string_view::npos) {
                    if (std::string_view(" -/.:,T").find(ch) == std::string_view::npos)
                        throw std::invalid_argument("Unsupported date/time literal");
                    mask += ch;
                    pattern.remove_prefix(1);
                    continue;
                }
                const std::size_t width = ch == 'y' ? 4 : ch == 'z' ? 3 : 2;
                const std::string token(width, ch);
                if (!pattern.starts_with(token) || mask.find(ch) != std::string::npos)
                    throw std::invalid_argument("Invalid or repeated date/time field");
                mask += ch == 'z' ? "+ZZ:zz" : token;
                pattern.remove_prefix(width);
            }
            if (!has('y') || !has('M') || !has('d') || has('h') != has('m') || (has('s') && !has('m')))
                throw std::invalid_argument("Expected yyyy, MM, dd and optional hh, mm, ss");
        }

        bool has(char field) const { return mask.find(field) != std::string::npos; }

        std::string format(std::chrono::sys_seconds value, std::chrono::minutes offset = {}) const {
            using namespace std::chrono;
            if (offset < -14h || offset > 14h || (!has('z') && offset != 0min)) return {};
            // MSVC's minutes has a 32-bit representation. Widen before adjusting the bounds.
            constexpr sys_seconds first = sys_days{ year{1}/January/1 };
            constexpr sys_seconds end = sys_days{ year{10000}/January/1 };
            if (value < first - offset || value >= end - offset) return {};
            const auto local = value + offset;
            const auto date = floor<days>(local);
            const year_month_day ymd{ date };
            const hh_mm_ss time{ local - date };
            auto text = mask;
            auto write = [&](char field, int number) {
                const auto pos = mask.find(field);
                if (pos == std::string::npos) return;
                const int width = field == 'y' ? 4 : 2;
                for (int i = width - 1; i >= 0; --i) {
                    text[pos + i] = static_cast<char>('0' + number % 10);
                    number /= 10;
                }
            };
            write('y', int(ymd.year()));
            write('M', unsigned(ymd.month()));
            write('d', unsigned(ymd.day()));
            write('h', static_cast<int>(time.hours().count()));
            write('m', static_cast<int>(time.minutes().count()));
            write('s', static_cast<int>(time.seconds().count()));
            if (has('z')) {
                const int total = static_cast<int>(abs(offset).count());
                text[mask.find('+')] = offset < 0min ? '-' : '+';
                write('Z', total / 60);
                write('z', total % 60);
            }
            return text;
        }

        std::optional<std::chrono::sys_seconds> parse(std::string_view text) const {
            if (text.size() != mask.size()) return std::nullopt;
            for (std::size_t i = 0; i < text.size(); ++i)
                if (!matches(text[i], i)) return std::nullopt;
            return decode(text);
        }

        bool accepts_edit(std::string_view text, std::string_view current) const {
            if (text.size() > mask.size()) return false;
            // A draft can have a gap at the caret, e.g. while replacing the month.
            std::size_t i = 0;
            while (i < text.size() && matches(text[i], i)) ++i;
            if (i == text.size()) return decode(text).has_value();
            if (text.size() == mask.size() || !current.ends_with(text.substr(i))) return false;
            for (; i < text.size(); ++i)
                if (!matches(text[i], i + mask.size() - text.size())) return false;
            return true;
        }

    private:
        // Only the constructor may change field widths and the expanded offset.
        std::string mask;

        bool matches(char ch, std::size_t pos) const {
            const char field = mask[pos];
            if (field == '+') return ch == '+' || ch == '-';
            if (std::string_view("yMdhmsZz").find(field) != std::string_view::npos)
                return ch >= '0' && ch <= '9';
            return ch == field;
        }

        // Fill unfinished fields only when checking whether a prefix is still editable.
        std::optional<std::chrono::sys_seconds> decode(std::string_view text) const {
            using namespace std::chrono;
            auto read = [&](char field, int fallback = 0) {
                auto pos = mask.find(field);
                if (pos >= text.size()) return fallback;
                int number = 0;
                while (pos < mask.size() && mask[pos] == field) {
                    if (pos == text.size()) return field == 'y' || number == 0 ? fallback : number * 10;
                    number = number * 10 + (text[pos++] - '0');
                }
                return number;
            };
            // Allow February 29 until the year is complete in day-first formats.
            const auto date = year{ read('y', 2000) } / read('M', 1) / read('d', 1);
            const int h = read('h'), m = read('m'), s = read('s');
            if (date.year() == year{0} || !date.ok() || h > 23 || m > 59 || s > 59) return std::nullopt;
            const auto mins = minutes{ read('z') };
            auto offset = hours{ read('Z') } + mins;
            if (mins > 59min || offset > 14h) return std::nullopt;
            const auto sign = mask.find('+');
            if (sign < text.size() && text[sign] == '-') offset = -offset;
            const sys_seconds midnight = sys_days{ date };
            return midnight + hours{ h } + minutes{ m } + seconds{ s } - offset;
        }
    };

    struct DateTimeBox : UnitBox {
        DateTimeFormat format;
        std::chrono::seconds hidden_time{};
        bool allow_empty = false;

        explicit DateTimeBox(std::string_view pattern = DateTimeFormat::default_pattern, TextBoxOptions input = {})
            : UnitBox(Label{}, std::move(input)), format(pattern) {
            if (options.hint.empty()) options.hint = pattern;
        }

        bool accepts(std::string_view text) const override {
            return format.accepts_edit(text, content) && UnitBox::accepts(text);
        }

        bool is_valid() const override {
            return allow_empty && content.empty() ? UnitBox::accepts(content) : value().has_value();
        }

        void clear() {
            UnitBox::clear();
            hidden_time = {};
        }

        std::optional<std::chrono::sys_seconds> value() const {
            auto result = format.parse(content);
            if (!result || !UnitBox::accepts(content)) return std::nullopt;
            return *result + hidden_time;
        }

        bool set_value(std::chrono::sys_seconds value, std::chrono::minutes offset = {}) {
            auto text = format.format(value, offset);
            const auto displayed = format.parse(text);
            if (!displayed || !UnitBox::accepts(text)) return false;
            // Keep seconds (or the time of day) omitted by the display format.
            hidden_time = value - *displayed;
            content = std::move(text);
            cursor = sel_anchor = static_cast<int>(content.size());
            scroll_x = 0.0f;
            return true;
        }
    };

} // namespace qui
