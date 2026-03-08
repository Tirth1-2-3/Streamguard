# AGENTS.md

## Project scope

Build a practical C++20 project called StreamGuard:
a streaming multi-pattern log matcher based on finite automata and regular languages.

## Non-negotiable rules

- Do not use `std::regex`, RE2, PCRE, Boost.Regex, or any external regex engine for the core matching logic.
- The regex engine must be implemented manually using lexer -> parser -> AST -> Thompson NFA -> NFA simulation.
- Keep the regex language restricted and documented.
- Do not try to implement full PCRE compatibility.
- Prefer clean, modular, readable C++20 code.
- Use CMake.
- Keep dependencies minimal.

## Build and test

- Configure: `cmake -S . -B build`
- Build: `cmake --build build`
- Test: `ctest --test-dir build --output-on-failure`
- Scan example: `./build/streamguard scan --rules examples/rules.json --input examples/sample.log`

## Required deliverables

- CLI executable: `streamguard`
- `scan` mode
- tests
- examples
- `README.md`
- `DESIGN.md`

## Coding conventions

- Use separate headers and source files.
- Avoid giant monolithic files.
- Add comments around automata logic.
- Favor correctness first, then optimize.
