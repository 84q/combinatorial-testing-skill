#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct {

namespace fs = std::filesystem;

struct Factor {
    std::string name;
    std::vector<std::string> levels;
};

using Assignment = std::vector<int>;
using Forbidden = std::vector<std::pair<int, int>>;

struct Model {
    std::vector<Factor> factors;
    std::vector<Forbidden> forbidden;
};

inline bool matches(const Forbidden& rule, const Assignment& row) {
    return std::all_of(rule.begin(), rule.end(), [&](const auto& term) {
        return row[term.first] == term.second;
    });
}

inline bool violates(const Model& model, const Assignment& row) {
    return std::any_of(model.forbidden.begin(), model.forbidden.end(),
                       [&](const Forbidden& rule) { return matches(rule, row); });
}

inline std::string read_file(const fs::path& path, std::size_t limit) {
    std::ifstream source(path, std::ios::binary);
    if (!source) {
        throw std::runtime_error("Cannot open " + path.u8string());
    }
    std::string data;
    char buffer[8192];
    while (source.read(buffer, sizeof buffer) || source.gcount() > 0) {
        const auto size = static_cast<std::size_t>(source.gcount());
        if (size > limit - data.size()) {
            throw std::runtime_error("Input size limit exceeded: " + path.u8string());
        }
        data.append(buffer, size);
    }
    if (source.bad() || !source.eof()) {
        throw std::runtime_error("Cannot read " + path.u8string());
    }
    return data;
}

inline std::vector<std::string_view> split(std::string_view value, char separator) {
    std::vector<std::string_view> parts;
    for (;;) {
        const auto end = value.find(separator);
        parts.push_back(value.substr(0, end));
        if (end == std::string_view::npos) {
            return parts;
        }
        value.remove_prefix(end + 1);
    }
}

inline std::string_view without_bom(std::string_view input) {
    if (input.substr(0, 3) == "\xef\xbb\xbf") {
        input.remove_prefix(3);
    }
    return input;
}

inline std::string_view without_cr(std::string_view line) {
    if (!line.empty() && line.back() == '\r') {
        line.remove_suffix(1);
    }
    return line;
}

inline std::uint64_t positive_integer(std::string_view value) {
    if (value.empty()) {
        throw std::runtime_error("Expected a positive integer");
    }
    std::uint64_t result = 0;
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    if (parsed.ec != std::errc() || parsed.ptr != end || result == 0) {
        throw std::runtime_error("Expected a positive integer");
    }
    return result;
}

inline bool valid_utf8(std::string_view text) {
    for (std::size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i++]);
        if (first < 0x80) {
            continue;
        }
        unsigned width;
        std::uint32_t code;
        std::uint32_t minimum;
        if (first >= 0xc2 && first <= 0xdf) {
            width = 1;
            code = first & 0x1fu;
            minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            width = 2;
            code = first & 0x0fu;
            minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            width = 3;
            code = first & 0x07u;
            minimum = 0x10000;
        } else {
            return false;
        }
        if (width > text.size() - i) {
            return false;
        }
        for (unsigned n = 0; n < width; ++n) {
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xc0u) != 0x80u) {
                return false;
            }
            code = (code << 6u) | (next & 0x3fu);
        }
        if (code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) {
            return false;
        }
    }
    return true;
}

inline std::string parse_label(std::string_view input) {
    std::string label;
    for (std::size_t i = 0; i < input.size(); ++i) {
        const auto ch = static_cast<unsigned char>(input[i]);
        if (ch < 0x20 || ch == 0x7f) {
            throw std::runtime_error("Unexpected control character in label");
        }
        if (ch != '\\') {
            label += input[i];
            continue;
        }
        if (++i == input.size()) {
            throw std::runtime_error("Incomplete label escape");
        }
        switch (input[i]) {
        case '\\': label += '\\'; break;
        case 't': label += '\t'; break;
        case 'r': label += '\r'; break;
        case 'n': label += '\n'; break;
        default: throw std::runtime_error("Unknown label escape");
        }
    }
    if (label.empty() || !valid_utf8(label)) {
        throw std::runtime_error("Expected a nonempty UTF-8 label");
    }
    return label;
}

inline Forbidden parse_rule(const Model& model, const std::vector<std::string_view>& fields) {
    Forbidden rule;
    for (std::size_t i = 1; i < fields.size(); ++i) {
        const auto term = split(fields[i], '=');
        if (term.size() != 2) {
            throw std::runtime_error("Expected factor=level indices in forbid row");
        }
        const auto factor = positive_integer(term[0]) - 1;
        const auto level = positive_integer(term[1]) - 1;
        if (factor >= model.factors.size() || level >= model.factors[factor].levels.size()) {
            throw std::runtime_error("Forbidden factor or level index is out of range");
        }
        rule.emplace_back(static_cast<int>(factor), static_cast<int>(level));
    }
    if (rule.empty()) {
        throw std::runtime_error("A forbid row must contain at least one term");
    }
    std::sort(rule.begin(), rule.end());
    for (std::size_t i = 1; i < rule.size(); ++i) {
        if (rule[i - 1].first == rule[i].first) {
            throw std::runtime_error("A forbid row may reference each factor only once");
        }
    }
    return rule;
}

inline Model read_model(const fs::path& path) {
    constexpr std::size_t max_factors = 256;
    constexpr std::size_t max_levels = 2048;
    constexpr std::size_t max_rules = 10000;

    const auto data = read_file(path, 1024 * 1024);
    const auto lines = split(without_bom(data), '\n');
    Model model;
    std::set<std::string> names;
    std::set<Forbidden> rules;
    std::size_t level_count = 0;
    for (std::size_t line = 0; line < lines.size(); ++line) {
        const auto entry = without_cr(lines[line]);
        if (entry.empty()) {
            continue;
        }
        try {
            const auto fields = split(entry, '\t');
            if (fields[0] == "factor") {
                if (!model.forbidden.empty() || fields.size() < 3) {
                    throw std::runtime_error("Expected factor, name, levels before all forbid rows");
                }
                level_count += fields.size() - 2;
                if (model.factors.size() == max_factors || level_count > max_levels) {
                    throw std::runtime_error("Factor or level count limit exceeded");
                }
                Factor factor{parse_label(fields[1]), {}};
                if (!names.insert(factor.name).second) {
                    throw std::runtime_error("Duplicate factor name");
                }
                std::set<std::string> levels;
                for (std::size_t i = 2; i < fields.size(); ++i) {
                    auto level = parse_label(fields[i]);
                    if (!levels.insert(level).second) {
                        throw std::runtime_error("Duplicate level");
                    }
                    factor.levels.push_back(std::move(level));
                }
                model.factors.push_back(std::move(factor));
            } else if (fields[0] == "forbid") {
                if (model.forbidden.size() == max_rules) {
                    throw std::runtime_error("Forbidden rule count limit exceeded");
                }
                auto rule = parse_rule(model, fields);
                if (!rules.insert(rule).second) {
                    throw std::runtime_error("Duplicate forbidden rule");
                }
                model.forbidden.push_back(std::move(rule));
            } else {
                throw std::runtime_error("Expected factor or forbid");
            }
        } catch (const std::runtime_error& error) {
            throw std::runtime_error("Model line " + std::to_string(line + 1) + ": " + error.what());
        }
    }
    if (model.factors.empty()) {
        throw std::runtime_error("The model must contain at least one factor");
    }
    return model;
}

} // namespace ct
