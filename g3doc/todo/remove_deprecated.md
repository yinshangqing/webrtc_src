<!-- go/cmark -->

<!--* freshness: {owner: 'daneel' reviewed: '2026-04-23'} *-->

# Plan: Iterative Removal of Deprecated Symbols

This document outlines the iterative process for identifying and removing
deprecated symbols from the WebRTC codebase. The goal is to safely retire old
APIs that have zero external footprint in `google3`.

## Removal Criteria

A symbol is a candidate for removal only if it meets **all** of the following:

1. **Zero External Usage:** No references found in `google3` (excluding
   `stable/webrtc` and internal WebRTC tests).
2. **Maturity:** The `[[deprecated]]` tag was added at least **3 months** ago.
3. **Batch Size:** No more than **10 symbols** are processed in a single
   iteration.

______________________________________________________________________

## Phase 1: Candidate Identification (Iterative)

Perform the following steps to generate a list of exactly 10 candidates for the
current removal cycle:

1. **Discovery:** Search the entire WebRTC codebase (excluding `third_party/`)
   for the `[[deprecated]]` attribute.
2. **Age Verification:** Use `git blame` on the identified lines. Discard any
   symbols where the deprecation tag was added less than 3 months ago.
3. **Usage Audit:** For each matured symbol, perform a broad `codesearch` in
   `google3` with the following filter:
   `content:<SymbolName> -file:stable/webrtc -file:test`
4. **Iteration Stop:** Continue the audit process until exactly **10 symbols**
   have been confirmed to have zero external results (ignoring matches in
   mirrors, generated code, or WebRTC-internal tests). Once 10 are found, stop
   the search.
5. **Documentation:** List the 10 selected symbols, their locations, and their
   modern equivalents.

______________________________________________________________________

## Phase 2: Execution and Validation

For the 10 selected candidates:

1. **Test Migration:** Update any internal WebRTC unit tests or regression tests
   that still use the deprecated symbol.
2. **Code Removal:** Delete the deprecated declarations and implementation.
3. **Bug Tracking:** If a `TODO` with a bug number was attached to the
   deprecated function and removed, add that bug number with a `webrtc:` prefix
   to the `Bug:` line in the commit message.
4. **Local Build:** Perform a clean build of all major targets (e.g.,
   `rtc_unittests`, `peerconnection_unittests`).
5. **Verification:** Run the relevant test suites and ensure 100% pass rate.
6. **Gerrit Upload:** Submit the changes for review.

______________________________________________________________________

## Phase 3: High-Usage Coordination

Symbols that return non-zero usage in `google3` must not be removed using this
process. Instead:

1. Identify the owner of the consuming code.
2. File a bug against the consuming team referencing the WebRTC deprecation.
3. Wait for the consuming team to migrate before moving the symbol to Phase 1 in
   a future iteration.
