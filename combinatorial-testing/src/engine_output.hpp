#pragma once

#include "model.hpp"

namespace ct {

enum class Format { tsv, csv, json };

class OutputReader {
public:
    OutputReader(std::string_view input, Format format) : input_(input), format_(format) {}

    void read(const Model& model, const std::vector<Assignment>& rows) {
        if (format_ == Format::json) {
            expect_json('{');
            equal(json_string(), "factors");
            expect_json(':');
            expect_json('[');
        }
        read_row(model, nullptr);
        if (format_ == Format::json) {
            expect_json(',');
            equal(json_string(), "cases");
            expect_json(':');
            expect_json('[');
        }
        for (std::size_t index = 0; index < rows.size(); ++index) {
            if (format_ == Format::json) {
                if (index != 0) expect_json(',');
                expect_json('[');
            }
            read_row(model, &rows[index]);
        }
        if (format_ == Format::json) {
            expect_json(']');
            expect_json('}');
            skip_json_space();
        }
        if (!input_.empty()) {
            malformed("unexpected data after the final case");
        }
    }

private:
    [[noreturn]] static void malformed(const char* reason) {
        throw std::runtime_error(std::string("Malformed staged output: ") + reason);
    }

    static void equal(std::string_view actual, std::string_view expected) {
        if (actual != expected) {
            throw std::runtime_error("Staged output does not preserve the verified factor or level labels");
        }
    }

    bool consume(char expected) {
        if (input_.empty() || input_.front() != expected) return false;
        input_.remove_prefix(1);
        return true;
    }

    void expect(char expected, const char* reason) {
        if (!consume(expected)) malformed(reason);
    }

    void skip_json_space() {
        const auto first = input_.find_first_not_of(" \t\r\n");
        input_.remove_prefix(first == std::string_view::npos ? input_.size() : first);
    }

    void expect_json(char expected) {
        skip_json_space();
        expect(expected, "unexpected JSON punctuation");
    }

    std::string_view unquoted_cell(std::string_view delimiters) {
        const auto end = input_.find_first_of(delimiters);
        const auto cell = input_.substr(0, end);
        input_.remove_prefix(cell.size());
        return cell;
    }

    std::string quoted_csv_cell() {
        std::string value;
        while (!input_.empty()) {
            const char ch = input_.front();
            input_.remove_prefix(1);
            if (ch == '"' && !consume('"')) return value;
            value += ch;
        }
        malformed("unterminated CSV quote");
    }

    std::string json_string() {
        expect_json('"');
        std::string value;
        while (!input_.empty()) {
            const char ch = input_.front();
            input_.remove_prefix(1);
            if (ch == '"') return value;
            if (static_cast<unsigned char>(ch) < 0x20u) malformed("control character inside JSON string");
            if (ch != '\\') {
                value += ch;
                continue;
            }
            if (input_.empty()) malformed("incomplete JSON escape");
            const char escape = input_.front();
            input_.remove_prefix(1);
            switch (escape) {
            case '"': value += '"'; break;
            case '\\': value += '\\'; break;
            case '/': value += '/'; break;
            case 't': value += '\t'; break;
            case 'r': value += '\r'; break;
            case 'n': value += '\n'; break;
            // This format emits Unicode directly as UTF-8 and requires no other escapes.
            default: malformed("unsupported JSON escape in staged output");
            }
        }
        malformed("unterminated JSON string");
    }

    void read_row(const Model& model, const Assignment* row) {
        for (std::size_t i = 0; i < model.factors.size(); ++i) {
            const auto& factor = model.factors[i];
            const auto& label = row ? factor.levels[(*row)[i]] : factor.name;
            if (format_ == Format::json) {
                if (i != 0) expect_json(',');
                equal(json_string(), label);
            } else if (format_ == Format::csv) {
                if (i != 0) expect(',', "wrong CSV row width");
                if (consume('"')) {
                    equal(quoted_csv_cell(), label);
                } else {
                    equal(unquoted_cell(",\r\n\""), label);
                }
            } else {
                if (i != 0) expect('\t', "wrong TSV row width");
                equal(unquoted_cell("\t\r\n"), label);
            }
        }
        if (format_ == Format::json) {
            expect_json(']');
        } else {
            if (format_ == Format::csv) expect('\r', "missing CSV CRLF");
            expect('\n', "wrong row width or missing line break");
        }
    }

    std::string_view input_;
    Format format_;
};

inline void verify_serialized(std::string_view input, const Model& model,
                              const std::vector<Assignment>& rows, Format format) {
    OutputReader(input, format).read(model, rows);
}

} // namespace ct
