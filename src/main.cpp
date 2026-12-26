#include "engine.hpp"
#include "oa.hpp"

#include <iostream>

namespace {

constexpr std::uint64_t default_oa_limit = 100'000;

void print_usage() {
    std::cerr << "Usage:\n"
              << "  ct-helper prepare MODEL PICT_MODEL\n"
              << "  ct-helper finalize MODEL PICT_TSV OUTPUT [tsv|csv|json]\n"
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
    if (command == "finalize" && (args.size() == 5 || args.size() == 6)) {
        const auto format = args.size() == 6 ? ct::format_from_name(args[5]) : ct::Format::tsv;
        const auto model = ct::read_model(path(2));
        const auto rows = ct::read_pict_rows(model, path(3));
        ct::verify_pairwise(model, rows);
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
