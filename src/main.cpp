#include "engine.hpp"
#include "oa.hpp"
#include "seed.hpp"

#include <iostream>
#include <optional>

namespace {

constexpr std::uint64_t default_oa_limit = 100'000;

void print_usage() {
    std::cerr << "Usage:\n"
              << "  ct-helper prepare MODEL PICT_MODEL\n"
              << "  ct-helper inspect-seed MODEL SEED_TSV\n"
              << "  ct-helper prepare MODEL PICT_MODEL SEED_TSV PICT_SEED_TSV [--drop-unknown-factors] [--clear-unknown-values]\n"
              << "  ct-helper finalize MODEL PICT_TSV OUTPUT [tsv|csv|json]\n"
              << "  ct-helper finalize MODEL PICT_TSV OUTPUT [FORMAT] --seed PICT_SEED_TSV\n"
              << "  ct-helper orthogonal MODEL CATALOG OUTPUT [tsv|csv|json] [--limit N]\n";
}

int run(const std::vector<std::string>& args) {
    if (args.size() < 2 || args[1] == "--help" || args[1] == "-h") {
        print_usage();
        return args.size() < 2 ? 2 : 0;
    }
    const auto path = [&](std::size_t i) { return ct::fs::u8path(args.at(i)); };
    const auto& command = args[1];
    if (command == "prepare" && args.size() == 4) {
        ct::write_new_file(path(3), ct::pict_model(ct::read_model(path(2))));
        return 0;
    }
    if (command == "inspect-seed" && args.size() == 4) {
        ct::inspect_seed(ct::read_model(path(2)), path(3));
        return 0;
    }
    if (command == "prepare" && args.size() >= 6) {
        bool drop_unknown_factors = false;
        bool clear_unknown_values = false;
        for (std::size_t i = 6; i < args.size(); ++i) {
            if (args[i] == "--drop-unknown-factors") drop_unknown_factors = true;
            else if (args[i] == "--clear-unknown-values") clear_unknown_values = true;
            else throw std::runtime_error("Unknown prepare option: " + args[i]);
        }
        const auto model = ct::read_model(path(2));
        const auto seeds = ct::read_seed(model, path(4), drop_unknown_factors, clear_unknown_values);
        for (const auto& seed : seeds.rows) {
            for (const auto& rule : model.forbidden) {
                const bool fully_assigned = std::all_of(rule.begin(), rule.end(), [&](const auto& term) {
                    return seed.values[static_cast<std::size_t>(term.first)] >= 0;
                });
                if (fully_assigned && ct::matches(rule, seed.values)) {
                    throw std::runtime_error("Seed row " + std::to_string(seed.source_line) +
                                             " violates a forbidden combination; edit or remove it before generation");
                }
            }
        }
        ct::write_new_file(path(3), ct::pict_model(model));
        ct::write_new_file(path(5), ct::pict_seed(model, seeds));
        return 0;
    }
    if (command == "finalize" && (args.size() == 5 || args.size() == 6 || args.size() == 7 || args.size() == 8)) {
        auto format = ct::Format::tsv;
        std::size_t option = 5;
        if (option < args.size() && args[option] != "--seed") format = ct::format_from_name(args[option++]);
        std::optional<ct::fs::path> seed_path;
        if (option < args.size()) {
            if (args[option] != "--seed" || option + 2 != args.size()) {
                throw std::runtime_error("Expected --seed PICT_SEED_TSV after the optional output format");
            }
            seed_path = path(option + 1);
        }
        const auto model = ct::read_model(path(2));
        const auto rows = ct::read_pict_rows(model, path(3));
        ct::verify_pairwise(model, rows);
        if (seed_path) ct::verify_seeds(model, rows, ct::read_pict_seed(model, *seed_path));
        ct::write_verified_output(path(4), model, rows, format);
        return 0;
    }
    if (command == "orthogonal" && args.size() >= 5 && args.size() <= 8) {
        std::size_t option = 5;
        auto format = ct::Format::tsv;
        if (option < args.size() && args[option] != "--limit") {
            format = ct::format_from_name(args[option++]);
        }
        auto limit = default_oa_limit;
        if (option < args.size() && args[option] == "--limit" && option + 2 == args.size()) {
            limit = ct::positive_integer(args[option + 1]);
            option += 2;
        }
        if (option == args.size()) {
            const auto model = ct::read_model(path(2));
            const auto rows = ct::orthogonal(model, path(3), limit);
            ct::verify_orthogonal(model, rows);
            ct::write_verified_output(path(4), model, rows, format);
            return 0;
        }
    }
    print_usage();
    return 2;
}

} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t* argv[]) {
#else
int main(int argc, char* argv[]) {
#endif
    try {
        std::vector<std::string> args;
        for (int i = 0; i < argc; ++i) {
#ifdef _WIN32
            args.push_back(ct::fs::path(argv[i]).u8string());
#else
            args.emplace_back(argv[i]);
#endif
        }
        return run(args);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
