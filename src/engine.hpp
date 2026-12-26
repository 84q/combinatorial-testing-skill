#pragma once

#include "model.hpp"
#include "engine_output.hpp"

#include <cerrno>
#include <chrono>
#include <sstream>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <stdio.h>
#elif defined(__linux__)
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace ct {

using Rows = std::vector<Assignment>;

inline std::string factor_code(std::size_t factor) {
    return "P" + std::to_string(factor + 1);
}

inline std::string level_code(std::size_t level) {
    return "V" + std::to_string(level + 1);
}

inline std::vector<std::size_t> pict_level_counts(const Model& model) {
    std::vector<std::size_t> counts;
    for (const auto& factor : model.factors) {
        counts.push_back(factor.levels.size());
    }
    if (counts.size() == 1) {
        // Two columns allow the ordinary pairwise PICT command for a single real factor.
        counts.push_back(1);
    }
    return counts;
}

inline std::string pict_model(const Model& model) {
    std::ostringstream encoded;
    const auto counts = pict_level_counts(model);
    for (std::size_t factor = 0; factor < counts.size(); ++factor) {
        encoded << factor_code(factor) << ": ";
        for (std::size_t level = 0; level < counts[factor]; ++level) {
            if (level != 0) {
                encoded << ", ";
            }
            encoded << level_code(level);
        }
        encoded << '\n';
    }
    for (const auto& rule : model.forbidden) {
        encoded << '(';
        for (std::size_t term = 0; term < rule.size(); ++term) {
            if (term != 0) {
                encoded << " OR ";
            }
            const auto [factor, level] = rule[term];
            encoded << '[' << factor_code(factor) << "] <> \"" << level_code(level) << '"';
        }
        encoded << ");\n";
    }
    return encoded.str();
}

inline int parse_pict_level(std::string_view cell, std::size_t count) {
    if (cell.empty() || cell.front() != 'V') {
        throw std::runtime_error("Invalid PICT level ID");
    }
    const auto level = positive_integer(cell.substr(1)) - 1;
    if (level >= count || cell != level_code(level)) {
        throw std::runtime_error("Unknown PICT level ID");
    }
    return static_cast<int>(level);
}

inline Rows read_pict_rows(const Model& model, const fs::path& path) {
    const auto data = read_file(path, 32 * 1024 * 1024);
    auto lines = split(without_bom(data), '\n');
    if (!lines.empty() && lines.back().empty()) {
        lines.pop_back();
    }
    if (lines.empty()) {
        throw std::runtime_error("PICT result is empty");
    }
    const auto counts = pict_level_counts(model);
    const auto header = split(without_cr(lines.front()), '\t');
    if (header.size() != counts.size()) {
        throw std::runtime_error("Unexpected PICT header width");
    }
    for (std::size_t column = 0; column < header.size(); ++column) {
        if (header[column] != factor_code(column)) {
            throw std::runtime_error("Unexpected PICT factor ID or column order");
        }
    }
    Rows rows;
    for (std::size_t line = 1; line < lines.size(); ++line) {
        try {
            const auto cells = split(without_cr(lines[line]), '\t');
            if (cells.size() != counts.size()) {
                throw std::runtime_error("Unexpected PICT row width");
            }
            Assignment row;
            row.reserve(model.factors.size());
            for (std::size_t column = 0; column < cells.size(); ++column) {
                const int level = parse_pict_level(cells[column], counts[column]);
                if (column < model.factors.size()) {
                    row.push_back(level);
                }
            }
            rows.push_back(std::move(row));
        } catch (const std::runtime_error& error) {
            throw std::runtime_error("PICT output line " + std::to_string(line + 1) + ": " + error.what());
        }
    }
    return rows;
}

class VerificationBudget {
public:
    void use(std::uint64_t steps = 1) {
        if (steps > remaining_) {
            throw std::runtime_error("VERIFY_LIMIT: Could not finish verifying the test cases");
        }
        remaining_ -= steps;
    }

private:
    std::uint64_t remaining_ = 100'000'000;
};

inline void verify_rows(const Model& model, const Rows& rows, VerificationBudget& budget) {
    if (rows.empty()) {
        throw std::runtime_error("No test cases to verify. The model may have no valid assignment");
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        if (row.size() != model.factors.size()) {
            throw std::runtime_error("Unexpected test case width");
        }
        for (std::size_t factor = 0; factor < row.size(); ++factor) {
            if (row[factor] < 0 ||
                static_cast<std::size_t>(row[factor]) >= model.factors[factor].levels.size()) {
                throw std::runtime_error("Unknown level in test case");
            }
        }
        for (const auto& rule : model.forbidden) {
            budget.use(rule.size());
            if (matches(rule, row)) {
                throw std::runtime_error("Forbidden combination in test case " + std::to_string(i + 1));
            }
        }
    }
}

class Feasibility {
public:
    Feasibility(const Model& model, VerificationBudget& budget)
        : model_(model), budget_(budget), rules_(model.factors.size()) {
        for (const auto& rule : model.forbidden) {
            for (const auto& term : rule) {
                rules_[term.first].push_back(&rule);
            }
        }
        for (std::size_t factor = 0; factor < rules_.size(); ++factor) {
            // Unconstrained factors can take any level after the constrained factors are assigned.
            if (!rules_[factor].empty()) {
                order_.push_back(factor);
            }
        }
        std::stable_sort(order_.begin(), order_.end(), [&](std::size_t a, std::size_t b) {
            if (model_.factors[a].levels.size() != model_.factors[b].levels.size()) {
                return model_.factors[a].levels.size() < model_.factors[b].levels.size();
            }
            return rules_[a].size() > rules_[b].size();
        });
    }

    bool has_completion(Assignment row, std::size_t first, std::size_t second) {
        if (violates_new_term(row, first) || (second != first && violates_new_term(row, second))) {
            return false;
        }
        return complete(row, 0);
    }

private:
    bool violates_new_term(const Assignment& row, std::size_t assigned) {
        for (const auto* rule : rules_[assigned]) {
            budget_.use(rule->size());
            if (matches(*rule, row)) {
                return true;
            }
        }
        return false;
    }

    bool complete(Assignment& row, std::size_t position) {
        while (position < order_.size() && row[order_[position]] != -1) {
            ++position;
        }
        if (position == order_.size()) {
            return true;
        }
        const auto factor = order_[position];
        for (std::size_t level = 0; level < model_.factors[factor].levels.size(); ++level) {
            budget_.use();
            row[factor] = static_cast<int>(level);
            if (!violates_new_term(row, factor) && complete(row, position + 1)) {
                return true;
            }
        }
        row[factor] = -1;
        return false;
    }

    const Model& model_;
    VerificationBudget& budget_;
    std::vector<std::vector<const Forbidden*>> rules_;
    std::vector<std::size_t> order_;
};

inline std::string describe_level(const Model& model, std::size_t factor, std::size_t level) {
    return model.factors[factor].name + "=" + model.factors[factor].levels[level];
}

inline void verify_pairwise(const Model& model, const Rows& rows) {
    VerificationBudget budget;
    verify_rows(model, rows, budget);
    Feasibility solver(model, budget);
    const auto columns = model.factors.size();
    Assignment fixed(columns, -1);
    if (columns == 1) {
        std::vector<bool> observed(model.factors[0].levels.size());
        for (const auto& row : rows) {
            observed[row[0]] = true;
        }
        for (std::size_t level = 0; level < observed.size(); ++level) {
            fixed[0] = static_cast<int>(level);
            if (!observed[level] && solver.has_completion(fixed, 0, 0)) {
                throw std::runtime_error("Missing feasible level: " + describe_level(model, 0, level));
            }
        }
        return;
    }

    for (std::size_t a = 0; a < columns; ++a) {
        for (std::size_t b = a + 1; b < columns; ++b) {
            const auto x_count = model.factors[a].levels.size();
            const auto y_count = model.factors[b].levels.size();
            std::vector<bool> observed(x_count * y_count);
            budget.use(rows.size() + observed.size());
            for (const auto& row : rows) {
                observed[row[a] * y_count + row[b]] = true;
            }
            for (std::size_t x = 0; x < x_count; ++x) {
                fixed[a] = static_cast<int>(x);
                for (std::size_t y = 0; y < y_count; ++y) {
                    if (observed[x * y_count + y]) {
                        continue;
                    }
                    fixed[b] = static_cast<int>(y);
                    if (solver.has_completion(fixed, a, b)) {
                        throw std::runtime_error("Missing feasible pair: " + describe_level(model, a, x) +
                                                 ", " + describe_level(model, b, y));
                    }
                }
            }
            fixed[b] = -1;
        }
        fixed[a] = -1;
    }
}

inline void verify_orthogonal(const Model& model, const Rows& rows) {
    VerificationBudget budget;
    verify_rows(model, rows, budget);
    const auto columns = model.factors.size();
    for (std::size_t a = 0; a < columns; ++a) {
        const auto x_count = model.factors[a].levels.size();
        std::vector<std::size_t> counts(x_count);
        for (const auto& row : rows) {
            ++counts[row[a]];
        }
        if (counts[0] == 0 ||
            !std::all_of(counts.begin(), counts.end(), [&](auto count) { return count == counts[0]; })) {
            throw std::runtime_error("Unequal level frequencies in orthogonal result");
        }
        for (std::size_t b = a + 1; b < columns; ++b) {
            const auto y_count = model.factors[b].levels.size();
            counts.assign(x_count * y_count, 0);
            budget.use(rows.size() + counts.size());
            for (const auto& row : rows) {
                ++counts[row[a] * y_count + row[b]];
            }
            if (counts[0] == 0 ||
                !std::all_of(counts.begin(), counts.end(), [&](auto count) { return count == counts[0]; })) {
                throw std::runtime_error("Unequal pair frequencies in orthogonal result");
            }
        }
    }
}

inline constexpr std::size_t output_limit = 128 * 1024 * 1024;

inline Format format_from_name(const std::string& name) {
    if (name == "tsv") return Format::tsv;
    if (name == "csv") return Format::csv;
    if (name == "json") return Format::json;
    throw std::runtime_error("Expected output format tsv, csv, or json");
}

inline void write_cell(std::ostream& stream, const std::string& cell, Format format) {
    if (format == Format::tsv) {
        if (cell.find_first_of("\t\r\n") != std::string::npos) {
            throw std::runtime_error("A label contains a tab or newline. Choose CSV or JSON output");
        }
        stream << cell;
        return;
    }
    if (format == Format::csv) {
        if (cell.find_first_of(",\"\r\n") == std::string::npos) {
            stream << cell;
        } else {
            stream << '"';
            for (char ch : cell) {
                if (ch == '"') stream << '"';
                stream << ch;
            }
            stream << '"';
        }
        return;
    }
    stream << '"';
    for (char ch : cell) {
        switch (ch) {
        case '"': stream << "\\\""; break;
        case '\\': stream << "\\\\"; break;
        case '\t': stream << "\\t"; break;
        case '\r': stream << "\\r"; break;
        case '\n': stream << "\\n"; break;
        default: stream << ch;
        }
    }
    stream << '"';
}

inline std::string serialize(const Model& model, const Rows& rows, Format format) {
    std::ostringstream output;
    const char separator = format == Format::tsv ? '\t' : ',';
    const char* eol = format == Format::csv ? "\r\n" : "\n";
    const bool json = format == Format::json;
    if (json) output << "{\"factors\":[";
    for (std::size_t i = 0; i < model.factors.size(); ++i) {
        if (i != 0) output << separator;
        write_cell(output, model.factors[i].name, format);
    }
    output << (json ? "],\"cases\":[\n" : eol);
    for (std::size_t r = 0; r < rows.size(); ++r) {
        if (json) output << '[';
        for (std::size_t i = 0; i < model.factors.size(); ++i) {
            if (i != 0) output << separator;
            write_cell(output, model.factors[i].levels[rows[r][i]], format);
        }
        if (json) {
            output << ']';
            if (r + 1 < rows.size()) output << ',';
        }
        output << eol;
        if (!output || output.tellp() > static_cast<std::streamoff>(output_limit - 3)) {
            throw std::runtime_error("Serialized output size limit exceeded");
        }
    }
    if (json) output << "]}\n";
    return output.str();
}

class Stage {
public:
    explicit Stage(const fs::path& output) {
        const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 100; ++attempt) {
            directory_ = output.parent_path() /
                         (".ct-stage-" + std::to_string(timestamp) + "-" + std::to_string(attempt));
            if (fs::create_directory(directory_)) {
                return;
            }
        }
        throw std::runtime_error("Cannot reserve a staging directory");
    }

    ~Stage() {
        std::error_code ignored;
        fs::remove(file(), ignored);
        fs::remove(directory_, ignored);
    }

    fs::path file() const { return directory_ / "content"; }

    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

private:
    fs::path directory_;
};

inline void publish_new_file(const fs::path& staged, const fs::path& target) {
#if defined(_WIN32)
    if (::MoveFileExW(staged.c_str(), target.c_str(), 0)) return;
    const auto error = std::error_code(static_cast<int>(::GetLastError()), std::system_category());
    throw fs::filesystem_error("Cannot publish output", staged, target, error);
#elif defined(__APPLE__)
    if (::renamex_np(staged.c_str(), target.c_str(), RENAME_EXCL) == 0) return;
    const int error = errno;
    if (error != ENOTSUP && error != EOPNOTSUPP && error != EINVAL && error != ENOSYS) {
        throw fs::filesystem_error("Cannot publish output", staged, target,
                                   std::error_code(error, std::generic_category()));
    }
#elif defined(__linux__) && defined(SYS_renameat2) && defined(RENAME_NOREPLACE)
    if (::syscall(SYS_renameat2, AT_FDCWD, staged.c_str(), AT_FDCWD, target.c_str(),
                  RENAME_NOREPLACE) == 0) return;
    const int error = errno;
    if (error != EOPNOTSUPP && error != EINVAL && error != ENOSYS) {
        throw fs::filesystem_error("Cannot publish output", staged, target,
                                   std::error_code(error, std::generic_category()));
    }
#endif
    // A hard link is a safe fallback when an exclusive rename is unavailable.
    fs::create_hard_link(staged, target);
}

template <typename Check>
inline void write_new_file(const fs::path& target, const std::string& bytes, Check check) {
    Stage stage(target);
    const auto staged = stage.file();
    std::ofstream output(staged, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
    if (!output) {
        throw std::runtime_error("Could not write staged output");
    }
    const auto actual = read_file(staged, bytes.size());
    if (actual != bytes) {
        throw std::runtime_error("Could not write and verify staged output");
    }
    check(actual);
    publish_new_file(staged, target);
}

inline void write_new_file(const fs::path& target, const std::string& bytes) {
    write_new_file(target, bytes, [](std::string_view) {});
}

inline void write_verified_output(const fs::path& target, const Model& model, const Rows& rows, Format format) {
    write_new_file(target, serialize(model, rows, format), [&](std::string_view staged) {
        verify_serialized(staged, model, rows, format);
    });
}

} // namespace ct
