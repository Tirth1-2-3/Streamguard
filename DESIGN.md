# StreamGuard Design

## Overview

This version keeps the project intentionally small and readable:

1. `Lexer` turns the regex subset into tokens.
2. `Parser` builds a simple AST with alternation, concatenation, repetition, classes, and anchors.
3. `Builder` converts the AST into Thompson NFA fragments.
4. The rule fragments are attached to one super-start state.
5. `StreamScanner` simulates the NFA with epsilon-closure while input arrives in chunks.

## Parser

The parser is a hand-written recursive descent parser with the usual precedence:

- postfix repetition
- concatenation
- alternation

Character classes are parsed in the lexer so the parser only needs to handle one token for `[a-z]`, `\d`, or `\w`.

## Thompson NFA

Every AST node becomes a fragment with one entry state and one exit state.

- literals and classes create one consuming edge
- alternation creates a fan-out and join
- repetition creates epsilon loops around the inner fragment
- anchors are zero-width edges checked during closure, not consuming edges

## Streaming simulation

The scanner stores:

- active states
- each active state’s start offset and start line/column
- pending longest matches
- current byte offset
- current line and column

At each position it:

1. seeds the super-start state
2. expands epsilon and anchor transitions
3. remembers any accepting states as pending matches
4. consumes the next byte
5. emits a pending match when that rule/start pair has no live path left

That gives practical longest-match behavior while still staying close to a straightforward NFA simulation.

## Input and rules

Rules come from a minimal built-in JSON reader that supports exactly what this project needs: arrays, objects, and strings. Input is read from a file or stdin in chunks, so matches continue across chunk boundaries.

