#pragma once

#include "engine.hpp"

#include <iostream>
#include <sstream>

namespace ct {

struct SeedRow {
    Assignment values;
    std::size_t source_line = 0;
};

struct SeedData {
    std::vector<SeedRow> rows;
    std::vector<std::string> unknown_factors;
    std::vector<std::pair<std::size_t, std::string>> unknown_levels;
};

inline std::string seed_location(const fs::path& path, std::size_t line) {
    return path.u8string() + ":" + std::to_string(line);
}

inline SeedData read_seed(const Model& model, const fs::path& path, bool drop_unknown_factors,
                          bool clear_unknown_levels) {
    const auto data = read_file(path, 32 * 1024 * 1024);
    auto lines = split(without_bom(data), '\n');
    if (!lines.empty() && lines.back().empty()) lines.pop_back();
    if (lines.empty()) throw std::runtime_error("Seed TSV is empty");

    const auto header = split(without_cr(lines.front()), '\t');
    if (header.empty() || header.front().empty()) throw std::runtime_error("Seed TSV has no factor header");
    std::vector<int> columns(header.size(), -1);
    std::set<std::string_view> seen;
    SeedData result;
    for (std::size_t input_column = 0; input_column < header.size(); ++input_column) {
        if (header[input_column].empty()) throw std::runtime_error("Seed TSV contains an empty header cell");
        if (!seen.insert(header[input_column]).second)
            throw std::runtime_error("Seed TSV contains a duplicate factor header: " + std::string(header[input_column]));
        auto factor = std::find_if(model.factors.begin(), model.factors.end(), [&](const Factor& item) {
            return item.name == header[input_column];
        });
        if (factor == model.factors.end()) {
            result.unknown_factors.emplace_back(header[input_column]);
            continue;
        }
        columns[input_column] = static_cast<int>(std::distance(model.factors.begin(), factor));
    }

    if (!result.unknown_factors.empty() && !drop_unknown_factors) {
        throw std::runtime_error("SEED_UNKNOWN_FACTOR: " + result.unknown_factors.front() +
                                 "; inspect with 'ct-helper inspect-seed' and rerun with --drop-unknown-factors after user approval");
    }

    std::set<std::pair<std::size_t, std::string>> unknown_level_set;
    for (std::size_t line = 1; line < lines.size(); ++line) {
        const auto entry = without_cr(lines[line]);
        if (entry.empty()) continue;
        const auto cells = split(entry, '\t');
        if (cells.size() != header.size()) {
            throw std::runtime_error(seed_location(path, line + 1) + ": expected " +
                                     std::to_string(header.size()) + " cells");
        }
        SeedRow row{Assignment(model.factors.size(), -1), line + 1};
        bool has_value = false;
        for (std::size_t input_column = 0; input_column < cells.size(); ++input_column) {
            const int factor_index = columns[input_column];
            if (factor_index < 0 || cells[input_column].empty()) continue;
            const auto factor = static_cast<std::size_t>(factor_index);
            const auto& levels = model.factors[factor].levels;
            const auto found = std::find(levels.begin(), levels.end(), cells[input_column]);
            if (found == levels.end()) {
                unknown_level_set.emplace(factor, std::string(cells[input_column]));
                if (!clear_unknown_levels) continue;
            } else {
                row.values[factor] = static_cast<int>(std::distance(levels.begin(), found));
                has_value = true;
            }
        }
        if (has_value) result.rows.push_back(std::move(row));
        else throw std::runtime_error(seed_location(path, line + 1) + ": seed row has no recognized specified values");
    }
    result.unknown_levels.assign(unknown_level_set.begin(), unknown_level_set.end());
    if (!result.unknown_levels.empty() && !clear_unknown_levels) {
        const auto& item = result.unknown_levels.front();
        throw std::runtime_error("SEED_UNKNOWN_LEVEL: " + model.factors[item.first].name + "=" + item.second +
                                 "; inspect with 'ct-helper inspect-seed' and rerun with --clear-unknown-values after user approval");
    }
    if (result.rows.empty()) throw std::runtime_error("Seed TSV has no data rows");
    return result;
}

inline void inspect_seed(const Model& model, const fs::path& path) {
    const auto data = read_file(path, 32 * 1024 * 1024);
    auto lines = split(without_bom(data), '\n');
    if (!lines.empty() && lines.back().empty()) lines.pop_back();
    if (lines.empty()) throw std::runtime_error("Seed TSV is empty");
    const auto header = split(without_cr(lines.front()), '\t');
    if (header.empty()) throw std::runtime_error("Seed TSV has no factor header");
    std::vector<int> columns(header.size(), -1);
    bool unknown = false;
    for (std::size_t col = 0; col < header.size(); ++col) {
        if (header[col].empty()) throw std::runtime_error("Seed TSV contains an empty header cell");
        for (std::size_t prior = 0; prior < col; ++prior) {
            if (header[prior] == header[col]) throw std::runtime_error("Seed TSV contains a duplicate factor header");
        }
        const auto found = std::find_if(model.factors.begin(), model.factors.end(), [&](const Factor& factor) {
            return factor.name == header[col];
        });
        if (found == model.factors.end()) {
            std::cout << "UNKNOWN_FACTOR\t" << (col + 1) << '\t' << header[col] << '\n';
            unknown = true;
        } else {
            columns[col] = static_cast<int>(std::distance(model.factors.begin(), found));
        }
    }
    std::size_t row_count = 0;
    for (std::size_t line = 1; line < lines.size(); ++line) {
        const auto entry = without_cr(lines[line]);
        if (entry.empty()) continue;
        const auto cells = split(entry, '\t');
        if (cells.size() != header.size()) {
            throw std::runtime_error(seed_location(path, line + 1) + ": expected " +
                                     std::to_string(header.size()) + " cells");
        }
        if (std::none_of(cells.begin(), cells.end(), [](std::string_view cell) { return !cell.empty(); })) {
            throw std::runtime_error(seed_location(path, line + 1) + ": seed row has no specified values");
        }
        ++row_count;
        for (std::size_t col = 0; col < cells.size(); ++col) {
            if (columns[col] < 0 || cells[col].empty()) continue;
            const auto& levels = model.factors[static_cast<std::size_t>(columns[col])].levels;
            if (std::find(levels.begin(), levels.end(), cells[col]) == levels.end()) {
                std::cout << "UNKNOWN_LEVEL\t" << (line + 1) << '\t' << (col + 1) << '\t'
                          << model.factors[static_cast<std::size_t>(columns[col])].name << '\t' << cells[col] << '\n';
                unknown = true;
            }
        }
    }
    if (row_count == 0) throw std::runtime_error("Seed TSV has no data rows");
    if (!unknown) std::cout << "NO_UNKNOWN_FACTORS_OR_LEVELS\n";
}

inline std::string pict_seed(const Model& model, const SeedData& seed) {
    std::ostringstream output;
    const auto counts = pict_level_counts(model);
    for (std::size_t factor = 0; factor < counts.size(); ++factor) {
        if (factor) output << '\t';
        output << factor_code(factor);
    }
    output << '\n';
    for (const auto& row : seed.rows) {
        for (std::size_t factor = 0; factor < counts.size(); ++factor) {
            if (factor) output << '\t';
            if (factor < row.values.size() && row.values[factor] >= 0)
                output << level_code(static_cast<std::size_t>(row.values[factor]));
        }
        output << '\n';
    }
    return output.str();
}

inline std::vector<Assignment> read_pict_seed(const Model& model, const fs::path& path) {
    const auto data = read_file(path, 32 * 1024 * 1024);
    auto lines = split(without_bom(data), '\n');
    if (!lines.empty() && lines.back().empty()) lines.pop_back();
    if (lines.empty()) throw std::runtime_error("PICT seed is empty");
    const auto counts = pict_level_counts(model);
    const auto header = split(without_cr(lines.front()), '\t');
    if (header.size() != counts.size()) throw std::runtime_error("Unexpected PICT seed header width");
    for (std::size_t col = 0; col < header.size(); ++col) {
        if (header[col] != factor_code(col)) throw std::runtime_error("Unexpected PICT seed factor ID or column order");
    }
    std::vector<Assignment> rows;
    for (std::size_t line = 1; line < lines.size(); ++line) {
        const auto cells = split(without_cr(lines[line]), '\t');
        if (cells.size() != counts.size()) throw std::runtime_error("Unexpected PICT seed row width at line " + std::to_string(line + 1));
        Assignment row(model.factors.size(), -1);
        bool has_value = false;
        for (std::size_t col = 0; col < cells.size(); ++col) {
            if (cells[col].empty()) continue;
            const int level = parse_pict_level(cells[col], counts[col]);
            if (col < row.size()) row[col] = level;
            has_value = true;
        }
        if (!has_value) throw std::runtime_error("PICT seed row has no specified values");
        rows.push_back(std::move(row));
    }
    if (rows.empty()) throw std::runtime_error("PICT seed TSV has no data rows");
    return rows;
}

inline void verify_seeds(const Model& model, const Rows& output, const std::vector<Assignment>& seeds) {
    for (std::size_t seed_index = 0; seed_index < seeds.size(); ++seed_index) {
        const auto& seed = seeds[seed_index];
        const auto found = std::find_if(output.begin(), output.end(), [&](const Assignment& row) {
            for (std::size_t factor = 0; factor < model.factors.size(); ++factor) {
                if (seed[factor] >= 0 && seed[factor] != row[factor]) return false;
            }
            return true;
        });
        if (found == output.end()) {
            throw std::runtime_error("Seed retention check failed for seed row " + std::to_string(seed_index + 1));
        }
    }
}

} // namespace ct
