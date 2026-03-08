# StreamGuard

StreamGuard is a small C++20 command-line tool for streaming log matching. It reads a JSON rules file, compiles each restricted regex-like pattern into an NFA with Thompson construction, merges the rule NFAs into one super-NFA, and scans files or stdin chunk by chunk without using `std::regex` or any external regex engine.

## What it does

- `scan` reads rules plus input and prints matches
- matching state survives chunk boundaries, so long patterns can continue across streamed input

## Supported regex subset

- literal characters
- concatenation
- alternation with `|`
- grouping with `()`
- repetition with `*`, `+`, `?`
- wildcard `.`
- character classes like `[abc]`
- ranges like `[a-z]` and `[0-9]`
- escaped metacharacters like `\.` and `\(`
- predefined classes `\d`, `\w`, `\s`
- anchors `^` and `$`

Semantics:

- `.` matches any byte except newline
- `^` matches start of input and positions after `\n`
- `$` matches end of input and positions before `\n`
- the scanner emits the longest non-empty match for each rule and start offset

## Unsupported syntax

- backreferences
- lookahead and lookbehind
- lazy quantifiers
- bounded repetition with `{...}`
- negated character classes like `[^a]`
- named captures
- PCRE compatibility beyond the subset above

Unsupported syntax is rejected with a clear error.

## Rules format

```json
[
  {"id":"R1","pattern":"ERROR.*timeout","label":"timeout_error","severity":"high"},
  {"id":"R2","pattern":"auth failed","label":"auth_failure","severity":"medium"}
]
```

Each rule must contain string fields `id`, `pattern`, `label`, and `severity`.

## Build

```sh
cmake -S . -B build
cmake --build build
```

## Test

```sh
ctest --test-dir build --output-on-failure
```

## Usage

```sh
./build/streamguard scan --rules examples/rules.json --input examples/sample.log
cat examples/sample.log | ./build/streamguard scan --rules examples/rules.json
```

Optional flag:

- `--chunk-size <n>` for `scan`

## Example output

```text
rule=R1 label=error_line severity=high offset=46 end=51 line=3 column=2
rule=R2 label=timeout severity=medium offset=64 end=71 line=3 column=20
rule=R5 label=error_timeout severity=high offset=46 end=71 line=3 column=2
```
