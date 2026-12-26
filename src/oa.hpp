#pragma once

#include "model.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace ct {
namespace oa_detail {

using Rule = std::vector<std::pair<int, int>>;
using Rows = std::vector<Assignment>;

struct Array {
    std::vector<int> levels;
    Rows rows;
};

struct Descriptor {
    std::filesystem::path path;
    std::vector<int> levels;
    std::size_t row_count = 0;
};

inline void validate_balance(const std::vector<int>& levels, const Rows& rows,
                             const std::string& context) {
    const auto invalid = [&context](const char* detail) {
        return std::runtime_error(context + ": " + detail);
    };
    if (levels.empty() || rows.empty()) {
        throw invalid("empty table");
    }
    for (const auto& row : rows) {
        if (row.size() != levels.size()) {
            throw invalid("inconsistent row width");
        }
        for (std::size_t column = 0; column < levels.size(); ++column) {
            if (row[column] < 0 || row[column] >= levels[column]) {
                throw invalid("value outside declared column levels");
            }
        }
    }
    for (std::size_t a = 0; a < levels.size(); ++a) {
        const auto left = static_cast<std::size_t>(levels[a]);
        if (left == 0 || left > rows.size() || rows.size() % left != 0) {
            throw invalid("row count is incompatible with column levels");
        }
        std::vector<std::size_t> frequencies(left);
        for (const auto& row : rows) {
            ++frequencies[static_cast<std::size_t>(row[a])];
        }
        if (std::any_of(frequencies.begin(), frequencies.end(), [&](std::size_t n) {
                return n != rows.size() / left;
            })) {
            throw invalid("uneven level counts");
        }
        for (std::size_t b = a + 1; b < levels.size(); ++b) {
            const auto right = static_cast<std::size_t>(levels[b]);
            if (right == 0 || left > rows.size() / right || rows.size() % (left * right) != 0) {
                throw invalid("row count is incompatible with pair levels");
            }
            frequencies.assign(left * right, 0);
            for (const auto& row : rows) {
                const auto x = static_cast<std::size_t>(row[a]);
                const auto y = static_cast<std::size_t>(row[b]);
                ++frequencies[x * right + y];
            }
            if (std::any_of(frequencies.begin(), frequencies.end(), [&](std::size_t n) {
                    return n != rows.size() / (left * right);
                })) {
                throw invalid("uneven level pair counts");
            }
        }
    }
}

inline bool data_line(const std::string& line) {
    const auto start = line.find_first_not_of(" \t\r\v\f");
    return start != std::string::npos && line[start] != '#';
}

inline std::vector<int> read_fields(const std::string& line, const std::string& context) {
    std::istringstream fields(line);
    std::vector<int> values;
    for (std::string field; fields >> field;) {
        if (field.front() == '#') {
            break;
        }
        int value = 0;
        const auto result = std::from_chars(field.data(), field.data() + field.size(), value);
        if (result.ec != std::errc{} || result.ptr != field.data() + field.size() || value < 0) {
            throw std::runtime_error(context + ": expected nonnegative integers");
        }
        values.push_back(value);
    }
    return values;
}

inline std::vector<int> read_header(std::ifstream& input, const std::string& context) {
    if (!input) {
        throw std::runtime_error(context + ": cannot open table");
    }
    for (std::string line; std::getline(input, line);) {
        if (!data_line(line)) {
            continue;
        }
        auto levels = read_fields(line, context);
        if (std::any_of(levels.begin(), levels.end(), [](int value) { return value < 2; })) {
            throw std::runtime_error(context + ": every catalog column must have at least two levels");
        }
        return levels;
    }
    if (input.bad()) {
        throw std::runtime_error(context + ": could not read table header");
    }
    throw std::runtime_error(context + ": missing column levels");
}

inline bool fits(std::vector<int> available, const std::vector<int>& levels) {
    for (const int size : levels) {
        if (size == 1) {
            continue;
        }
        const auto match = std::find(available.begin(), available.end(), size);
        if (match == available.end()) {
            return false;
        }
        *match = 0;
    }
    return true;
}

inline std::optional<Descriptor> describe(const std::filesystem::path& path,
                                          const std::vector<int>& levels) {
    const auto context = "OA_INVALID_CATALOG: " + path.filename().u8string();
    std::ifstream input(path);
    Descriptor descriptor{path, read_header(input, context)};
    if (!fits(descriptor.levels, levels)) {
        return std::nullopt;
    }
    for (std::string line; std::getline(input, line);) {
        if (data_line(line)) {
            ++descriptor.row_count;
        }
    }
    if (input.bad()) {
        throw std::runtime_error(context + ": could not count table rows");
    }
    if (descriptor.row_count == 0) {
        throw std::runtime_error(context + ": empty table");
    }
    return descriptor;
}

inline Array load(const Descriptor& descriptor) {
    const auto context = "OA_INVALID_CATALOG: " + descriptor.path.filename().u8string();
    std::ifstream input(descriptor.path);
    Array array{read_header(input, context), {}};
    if (array.levels != descriptor.levels) {
        throw std::runtime_error(context + ": column levels changed during catalog scan");
    }
    for (std::string line; std::getline(input, line);) {
        if (data_line(line)) {
            array.rows.push_back(read_fields(line, context));
        }
    }
    if (input.bad()) {
        throw std::runtime_error(context + ": could not read table rows");
    }
    if (array.rows.size() != descriptor.row_count) {
        throw std::runtime_error(context + ": row count changed during catalog scan");
    }
    validate_balance(array.levels, array.rows, context);
    return array;
}

inline bool violates(const Assignment& row, const Rule& rule) {
    return std::all_of(rule.begin(), rule.end(), [&](const auto& term) {
        return row[static_cast<std::size_t>(term.first)] == term.second;
    });
}

class Search {
public:
    Search(const Array& array, const std::vector<int>& levels, const std::vector<Rule>& rules,
           std::uint64_t& remaining)
        : array_(array), levels_(levels), remaining_(remaining), used_(array.levels.size()),
          rows_(array.rows.size(), Assignment(levels.size(), -1)) {
        std::vector<bool> constrained(levels.size());
        for (const auto& rule : rules) {
            for (const auto& term : rule) {
                constrained[static_cast<std::size_t>(term.first)] = true;
            }
        }
        std::vector<std::size_t> depth(levels.size());
        for (std::size_t factor = 0; factor < levels.size(); ++factor) {
            if (levels[factor] == 1) {
                for (auto& row : rows_) {
                    row[factor] = 0;
                }
            } else if (constrained[factor]) {
                depth[factor] = order_.size();
                order_.push_back(factor);
            } else {
                unconstrained_.push_back(factor);
            }
        }
        rules_at_depth_.resize(order_.size());
        for (const auto& rule : rules) {
            std::size_t last = 0;
            for (const auto& term : rule) {
                last = std::max(last, depth[static_cast<std::size_t>(term.first)]);
            }
            rules_at_depth_[last].push_back(&rule);
        }
    }

    Rows run() {
        if (!assign(0)) {
            return {};
        }
        for (const std::size_t factor : unconstrained_) {
            for (std::size_t column = 0; column < used_.size(); ++column) {
                if (!used_[column] && array_.levels[column] == levels_[factor]) {
                    used_[column] = true;
                    for (std::size_t i = 0; i < rows_.size(); ++i) {
                        rows_[i][factor] = array_.rows[i][column];
                    }
                    break;
                }
            }
        }
        return std::move(rows_);
    }

private:
    bool assign(std::size_t depth) {
        if (depth == order_.size()) {
            return true;
        }
        const auto factor = order_[depth];
        for (std::size_t column = 0; column < used_.size(); ++column) {
            if (used_[column] || array_.levels[column] != levels_[factor]) {
                continue;
            }
            used_[column] = true;
            std::vector<int> labels(static_cast<std::size_t>(levels_[factor]));
            std::iota(labels.begin(), labels.end(), 0);
            do {
                if (remaining_ == 0) {
                    throw std::runtime_error(
                        "OA_SEARCH_LIMIT: no compatible assignment found within the search limit");
                }
                --remaining_;
                for (std::size_t i = 0; i < rows_.size(); ++i) {
                    rows_[i][factor] = labels[static_cast<std::size_t>(array_.rows[i][column])];
                }
                if (permits(depth) && assign(depth + 1)) {
                    return true;
                }
            } while (std::next_permutation(labels.begin(), labels.end()));
            used_[column] = false;
        }
        return false;
    }

    bool permits(std::size_t depth) const {
        for (const auto* rule : rules_at_depth_[depth]) {
            for (const auto& row : rows_) {
                if (violates(row, *rule)) {
                    return false;
                }
            }
        }
        return true;
    }

    const Array& array_;
    const std::vector<int>& levels_;
    std::uint64_t& remaining_;
    std::vector<bool> used_;
    Rows rows_;
    std::vector<std::size_t> order_;
    std::vector<std::size_t> unconstrained_;
    std::vector<std::vector<const Rule*>> rules_at_depth_;
};

}  // namespace oa_detail

inline std::vector<Assignment> orthogonal(const Model& model, const std::filesystem::path& catalog,
                                          std::uint64_t limit) {
    using namespace oa_detail;
    if (model.factors.empty()) {
        throw std::runtime_error("OA_NO_MATCH: no factors");
    }
    std::vector<int> levels;
    for (const auto& factor : model.factors) {
        levels.push_back(static_cast<int>(factor.levels.size()));
    }
    std::vector<std::filesystem::path> paths;
    for (const auto& entry : std::filesystem::directory_iterator(catalog)) {
        if (entry.path().extension() == ".oa" && entry.is_regular_file()) {
            paths.push_back(entry.path());
        }
    }
    if (paths.empty()) {
        throw std::runtime_error("OA_INVALID_CATALOG: no .oa data files");
    }
    std::sort(paths.begin(), paths.end());
    std::vector<Descriptor> candidates;
    for (const auto& path : paths) {
        if (auto descriptor = describe(path, levels)) {
            candidates.push_back(std::move(*descriptor));
        }
    }
    if (candidates.empty()) {
        throw std::runtime_error("OA_NO_MATCH: no catalog table has enough columns of the required sizes");
    }
    std::sort(candidates.begin(), candidates.end(), [](const Descriptor& left, const Descriptor& right) {
        return std::make_tuple(left.row_count, left.path.filename().u8string()) <
               std::make_tuple(right.row_count, right.path.filename().u8string());
    });

    // Fixed factors have their only value in every row. Remove them from search rules.
    std::vector<Rule> rules;
    for (const auto& forbidden : model.forbidden) {
        Rule active;
        for (const auto& term : forbidden) {
            if (levels[static_cast<std::size_t>(term.first)] != 1) {
                active.push_back(term);
            }
        }
        // A strength-two table must contain every level and every pair of levels.
        if (active.size() <= 2) {
            throw std::runtime_error(
                "OA_FORBIDDEN: a rule forbids a level or pair required by every orthogonal array");
        }
        rules.push_back(std::move(active));
    }

    for (const auto& descriptor : candidates) {
        const auto array = load(descriptor);
        auto rows = Search(array, levels, rules, limit).run();
        if (rows.empty()) {
            continue;
        }
        validate_balance(levels, rows, "OA_INTERNAL");
        for (const auto& row : rows) {
            for (const auto& rule : model.forbidden) {
                if (violates(row, rule)) {
                    throw std::runtime_error("OA_INTERNAL: an output row violates a constraint");
                }
            }
        }
        return rows;
    }
    throw std::runtime_error("OA_FORBIDDEN: no assignment in the matching catalog tables satisfies the restrictions");
}

}  // namespace ct
