#pragma once

#include "../../backend/input.hpp"
#include "../../core/types.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace qui::detail {

    // Borrow TextBox state for one render pass. All positions are UTF-8 byte offsets.
    struct TextEdit {
        std::string& content;
        int& cursor;
        int& sel_anchor;
        float& blink_timer;
        int len = static_cast<int>(content.size());
        bool submitted = false;
        bool text_changed = false;

        int prev_char_pos(int pos) const {
            if (pos <= 0) return 0;
            int p = pos - 1;
            while (p > 0 && ((static_cast<uint8_t>(content[static_cast<size_t>(p)]) & 0xC0) == 0x80)) --p;
            return p;
        }

        int next_char_pos(int pos) const {
            if (pos >= len) return len;
            int p = pos + 1;
            while (p < len && ((static_cast<uint8_t>(content[static_cast<size_t>(p)]) & 0xC0) == 0x80)) ++p;
            return p;
        }

        bool is_space_at(int pos) const {
            if (pos < 0 || pos >= len) return false;
            const unsigned char ch = static_cast<unsigned char>(content[static_cast<size_t>(pos)]);
            return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
        }

        bool is_word_char_at(int pos) const {
            if (pos < 0 || pos >= len) return false;
            const unsigned char ch = static_cast<unsigned char>(content[static_cast<size_t>(pos)]);
            if (ch >= 0x80) return true;
            return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') || ch == '_';
        }

        int prev_word_pos(int pos) const {
            int p = pos;
            while (p > 0 && is_space_at(prev_char_pos(p))) p = prev_char_pos(p);
            if (p <= 0) return 0;
            const int q = prev_char_pos(p);
            if (is_word_char_at(q)) {
                while (p > 0 && is_word_char_at(prev_char_pos(p))) p = prev_char_pos(p);
            }
            else {
                while (p > 0) {
                    const int prev = prev_char_pos(p);
                    if (is_space_at(prev) || is_word_char_at(prev)) break;
                    p = prev;
                }
            }
            return p;
        }

        int next_word_pos(int pos) const {
            int p = pos;
            while (p < len && is_space_at(p)) p = next_char_pos(p);
            if (p >= len) return len;
            if (is_word_char_at(p)) {
                while (p < len && is_word_char_at(p)) p = next_char_pos(p);
            }
            else {
                while (p < len && !is_space_at(p) && !is_word_char_at(p)) p = next_char_pos(p);
            }
            return p;
        }

        // Validate the entire edit before committing it, including a paste over a selection.
        bool replace(int first, int last, std::string_view bytes, const text_validator_t& validator) {
            if (validator) {
                auto proposed = content;
                proposed.replace(first, last - first, bytes);
                if (!validator(proposed)) return false;
                content = std::move(proposed);
            }
            else content.replace(first, last - first, bytes);
            len = static_cast<int>(content.size());
            cursor = sel_anchor = first + static_cast<int>(bytes.size());
            blink_timer = 0.0f;
            text_changed = true;
            return true;
        }

        void handle_keyboard(size_t max_length, bool hide_content, const text_validator_t& validator = {}) {
            auto delete_selection = [&]() {
                replace(std::min(cursor, sel_anchor), std::max(cursor, sel_anchor), {}, validator);
            };
            auto insert_bytes = [&](const char* str, int add_len) {
                const int a = std::min(cursor, sel_anchor);
                const int b = std::max(cursor, sel_anchor);
                int copy_len = add_len;
                if (max_length > 0) {
                    const int avail = std::max(0, static_cast<int>(max_length) - (len - (b - a)));
                    if (validator && add_len > avail) return;
                    copy_len = std::min(copy_len, avail);
                    while (copy_len > 0 && copy_len < add_len && (str[copy_len] & 0xC0) == 0x80) --copy_len;
                }
                if (copy_len <= 0) return;
                replace(a, b, { str, static_cast<size_t>(copy_len) }, validator);
            };

            const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
            const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
            const bool super = IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
            const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
#ifdef __APPLE__
            const bool cmd_mod = super;
            const bool word_mod = alt;
            (void)ctrl;
#else
            const bool cmd_mod = ctrl;
            const bool word_mod = ctrl;
            (void)super;
#endif

            bool saw_char_7 = false;
            bool saw_char_1 = false;
            int cp = 0;
            while ((cp = GetCharPressed()) > 0) {
                if (cp == '7') saw_char_7 = true;
                if (cp == '1') saw_char_1 = true;
                if (cp >= 32 && !(cmd_mod && !alt)) {
                    int utf8_len = 0;
                    const char* utf8 = CodepointToUTF8(cp, &utf8_len);
                    if (utf8 && utf8_len > 0) insert_bytes(utf8, utf8_len);
                }
            }

            if (cmd_mod && IsKeyPressed(KEY_A)) {
                sel_anchor = 0;
                cursor = len;
            }
            if (cmd_mod && (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_X)) && !hide_content && cursor != sel_anchor) {
                const int a = std::min(cursor, sel_anchor);
                const int b = std::max(cursor, sel_anchor);
                const std::string sel = content.substr(static_cast<size_t>(a), static_cast<size_t>(b - a));
                SetClipboardText(sel.c_str());
                if (IsKeyPressed(KEY_X)) delete_selection();
            }
            if (cmd_mod && IsKeyPressed(KEY_V)) {
                const char* clip = GetClipboardText();
                if (clip) {
                    std::string clean;
                    for (const char* c = clip; *c; ++c) {
                        if (*c != '\r' && *c != '\n') clean.push_back(*c);
                    }
                    // Dropping line breaks could silently turn two numbers into a different amount.
                    if (!validator || clean.size() == std::string_view(clip).size())
                        insert_bytes(clean.c_str(), static_cast<int>(clean.size()));
                }
            }

            if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
                if (cursor != sel_anchor) delete_selection();
                else if (cursor > 0) {
                    int prev = word_mod ? prev_word_pos(cursor) : prev_char_pos(cursor);
#ifdef __APPLE__
                    if (cmd_mod) prev = 0;
#endif
                    replace(prev, cursor, {}, validator);
                }
                blink_timer = 0.0f;
            }
            if (IsKeyPressed(KEY_DELETE) || IsKeyPressedRepeat(KEY_DELETE)) {
                if (cursor != sel_anchor) delete_selection();
                else if (cursor < len) {
                    const int nxt = next_char_pos(cursor);
                    replace(cursor, nxt, {}, validator);
                }
                blink_timer = 0.0f;
            }

            const bool kp7_as_home = (IsKeyPressed(KEY_KP_7) || IsKeyPressedRepeat(KEY_KP_7)) && !saw_char_7 && !detail::is_num_lock_on();
            const bool kp1_as_end = (IsKeyPressed(KEY_KP_1) || IsKeyPressedRepeat(KEY_KP_1)) && !saw_char_1 && !detail::is_num_lock_on();
            bool go_home = IsKeyPressed(KEY_HOME) || IsKeyPressedRepeat(KEY_HOME) || detail::is_home_key_pressed() || kp7_as_home;
            bool go_end = IsKeyPressed(KEY_END) || IsKeyPressedRepeat(KEY_END) || detail::is_end_key_pressed() || kp1_as_end;
#ifdef __APPLE__
            if (cmd_mod && (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT))) go_home = true;
            if (cmd_mod && (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))) go_end = true;
#endif

            if (!go_home && (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT))) {
                if (cursor != sel_anchor && !shift && !word_mod) {
                    cursor = std::min(cursor, sel_anchor);
                }
                else {
                    cursor = word_mod ? prev_word_pos(cursor) : prev_char_pos(cursor);
                }
                if (!shift) sel_anchor = cursor;
                blink_timer = 0.0f;
            }
            if (!go_end && (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))) {
                if (cursor != sel_anchor && !shift && !word_mod) {
                    cursor = std::max(cursor, sel_anchor);
                }
                else {
                    cursor = word_mod ? next_word_pos(cursor) : next_char_pos(cursor);
                }
                if (!shift) sel_anchor = cursor;
                blink_timer = 0.0f;
            }

            const bool effective_shift = shift || detail::is_home_end_shift_forced();
            if (go_home) {
                cursor = 0;
                if (!effective_shift) sel_anchor = cursor;
                blink_timer = 0.0f;
            }
            if (go_end) {
                cursor = len;
                if (!effective_shift) sel_anchor = cursor;
                blink_timer = 0.0f;
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                submitted = true;
            }
        }
    };

} // namespace qui::detail
