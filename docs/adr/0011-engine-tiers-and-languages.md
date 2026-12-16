# 0011: Search Engine Tiers And Languages

- Status: Accepted
- Date: 2026-12-12

## Context

OpenSERP reports google, bing, duckduckgo, yandex, baidu, and ecosia. The
documents never listed accepted engines, disagreed on the default language
(`EN` vs `null`), and did not define the `too_large` threshold.

## Decision

- All six engines are accepted. Settings arrange them in three ordered tiers;
  the default is `main: [google]`, `secondary: [bing, duckduckgo]`,
  `backup: [baidu, yandex, ecosia]`. The user may reassign any engine.
- An expansion searches as a cascade, once per configured language:
  1. Query every `main` engine.
  2. If every main engine failed, or the merged distinct organic results are
     fewer than `resultLimit`, query every `secondary` engine.
  3. If the result is still failed or short, query `backup` engines one at a
     time in their listed order until satisfied or exhausted.
- An engine counts as failed when OpenSERP returns an error or times out for
  it. The expansion completes if any engine succeeded, recording the rest in
  `failedEngines`; it fails without mutation if every queried engine failed.
- When several engines return the same page or suggestion, tier order then
  rank decides display order. Nothing is discarded.
- Languages: the global default is `["EN"]` after a fresh install and is user
  configurable. A project holds 1 to 3 languages, initialised from the global
  default. Each language runs its own cascade; occurrences record their
  language.
- `maxExtractionBytes` defaults to 2 MiB and is configurable globally and per
  project. Larger extractions are marked `too_large`.

## Consequences

- Most expansions query only Google. Google results often carry redirect
  identities that cannot be extracted (ADR 0003), so extraction is unavailable
  more often than with a parallel multi-engine default. Users who prefer
  breadth can move engines into `main`.
- Selecting 3 languages triples the minimum searches per expansion.
- The portable schema gains `engineTiers`, `languages`, and
  `maxExtractionBytes`; it replaces `engines` and `language` before
  `schemaVersion` 1 is released.
