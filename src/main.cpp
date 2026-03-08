#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#include "streamguard/engine.hpp"
#include "streamguard/errors.hpp"
#include "streamguard/rules.hpp"

namespace streamguard {

namespace {

struct Options {
  std::string rules;
  std::optional<std::string> input;
  std::size_t chunk_size = 4096;
};

[[nodiscard]] std::size_t parse_size(const std::string &text, const std::string &name) {
  std::size_t value = 0;
  try {
    value = static_cast<std::size_t>(std::stoull(text));
  } catch (const std::exception &) {
    throw CliError("invalid value for " + name + ": " + text);
  }
  if (value == 0) {
    throw CliError(name + " must be greater than zero");
  }
  return value;
}

[[nodiscard]] Options common_options(int argc, char **argv, int start) {
  Options options;
  for (int i = start; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "--rules") {
      if (i + 1 >= argc) {
        throw CliError("--rules requires a path");
      }
      options.rules = argv[++i];
    } else if (arg == "--input") {
      if (i + 1 >= argc) {
        throw CliError("--input requires a path");
      }
      options.input = std::string(argv[++i]);
    } else if (arg == "--chunk-size") {
      if (i + 1 >= argc) {
        throw CliError("--chunk-size requires a number");
      }
      options.chunk_size = parse_size(argv[++i], "--chunk-size");
    } else {
      throw CliError("unknown option: " + std::string(arg));
    }
  }

  if (options.rules.empty()) {
    throw CliError("--rules is required");
  }
  return options;
}

[[nodiscard]] std::istream &open_input(
    const std::optional<std::string> &path,
    std::ifstream &file) {
  if (!path.has_value()) {
    return std::cin;
  }
  file.open(*path, std::ios::binary);
  if (!file) {
    throw CliError("unable to open input file: " + *path);
  }
  return file;
}

void usage(std::ostream &out) {
  out << "Usage:\n"
      << "  streamguard scan --rules <file> [--input <file>] [--chunk-size <n>]\n";
}

int run_scan(int argc, char **argv) {
  const Options options = common_options(argc, argv, 2);
  Program program = build_program(load_rules_from_file(options.rules));
  StreamScanner scanner(program);

  std::ifstream file;
  std::istream &input = open_input(options.input, file);
  const ScanStats stats = scan_stream(input, scanner, options.chunk_size, [](const Match &match) {
    std::cout << "rule=" << match.rule_id
              << " label=" << match.label
              << " severity=" << match.severity
              << " offset=" << match.start_offset
              << " end=" << match.end_offset
              << " line=" << match.line
              << " column=" << match.column
              << '\n';
  });
  (void)stats;
  return EXIT_SUCCESS;
}

}  // namespace

}  // namespace streamguard

int main(int argc, char **argv) {
  using namespace streamguard;

  try {
    if (argc < 2) {
      usage(std::cerr);
      return EXIT_FAILURE;
    }

    const std::string_view mode = argv[1];
    if (mode == "--help" || mode == "-h") {
      usage(std::cout);
      return EXIT_SUCCESS;
    }
    if (mode == "scan") {
      return run_scan(argc, argv);
    }

    throw CliError("unknown subcommand: " + std::string(mode));
  } catch (const Error &error) {
    std::cerr << "streamguard: " << error.what() << '\n';
    return EXIT_FAILURE;
  } catch (const std::exception &error) {
    std::cerr << "streamguard: unexpected error: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
