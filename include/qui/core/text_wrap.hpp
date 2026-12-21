#pragma once

#include "../backend/fonts.hpp"
#include "../backend/ui_font.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace qui {

    inline std::vector<std::string> wrap_text_lines(const detail::UiFont& font, const char* text, float font_size, float max_w) {
        std::vector<std::string> lines;
        if (!text) {
            lines.emplace_back();
            return lines;
        }
        std::string current_line;
        const char* p = text;

        while (*p) {
            if (*p == '\n') {
                lines.push_back(current_line);
                current_line.clear();
                ++p;
                continue;
            }
            const char* word_start = p;
            while (*p && *p != ' ' && *p != '\n') ++p;
            std::string word(word_start, static_cast<size_t>(p - word_start));
            if (*p == ' ') ++p;

            std::string candidate = current_line.empty() ? word : (current_line + " " + word);
            if (!current_line.empty() && detail::measure_ui_text(font, candidate.c_str(), font_size).x > max_w) {
                lines.push_back(current_line);
                current_line = std::move(word);
            }
            else {
                current_line = std::move(candidate);
            }
        }
        if (!current_line.empty() || lines.empty()) lines.push_back(std::move(current_line));
        return lines;
    }

} // namespace qui
