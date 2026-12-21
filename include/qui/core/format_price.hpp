#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>

namespace qui {

    inline std::string format_price(double amount, const std::string& currency = "$") {
        char raw[64];
        std::snprintf(raw, sizeof(raw), "%.2f", std::fabs(amount));
        std::string num(raw);
        const size_t dot = num.find('.');
        const std::string int_part = (dot == std::string::npos) ? num : num.substr(0, dot);
        const std::string frac_part = (dot == std::string::npos) ? "" : num.substr(dot);

        std::string grouped;
        const size_t n = int_part.size();
        for (size_t i = 0; i < n; ++i) {
            if (i > 0 && ((n - i) % 3 == 0)) grouped.push_back(',');
            grouped.push_back(int_part[i]);
        }
        return (amount < 0.0 ? "-" : "") + currency + grouped + frac_part;
    }

} // namespace qui
