# Stage 2: Domain Core

## Outcome

Implement and test the rules that define a project before connecting them to
OpenSERP, HTTP, jobs, or the browser:

- Strong identifiers and controlled enums.
- Project and graph data structures.
- Referential integrity and graph invariants.
- URL and page identity.
- Topic candidate extraction, normalization, and merging.
- Unicode-aware lexical similarity.
- Drift scoring.

No domain test may access HTTP, the filesystem, wall-clock time, OpenSERP, or
React state.

Work test-first at every checkpoint in this stage: write one case from the Test
Contract, see it fail for the intended reason, then implement. Existing tests are
not changed, deleted, skipped, or weakened without your explicit approval.

## Source Layout

Create files only as they receive code:

```text
src/domain/
  ids.hpp
  clock.hpp
  enums.hpp
  errors.hpp
  project.hpp
  graph.hpp
  validation.hpp
  validation.cpp
  page_identity.hpp
  topic_candidate.hpp
  text_normalizer.hpp
  text_normalizer.cpp
  lexical_scorer.hpp
  lexical_scorer.cpp
  drift.hpp
  drift.cpp

src/infrastructure/identity/
  url_canonicalizer.hpp
  url_canonicalizer.cpp
  tracking_parameter_filter.hpp
  tracking_parameter_filter.cpp

tests/domain/
  ids_test.cpp
  project_validation_test.cpp
  page_identity_test.cpp
  topic_candidate_test.cpp
  lexical_scorer_test.cpp
  drift_test.cpp
```

URL parsing is a pure infrastructure rule, not a domain rule. `domain` defines
the page-key concepts and ports; `infrastructure/identity` implements direct URL
canonicalization and Google redirect fallback.

## Checkpoint 2.1: IDs, Time, And Enums

### Code To Write

Create opaque strong IDs so a `TopicId` cannot be passed where a `PageId` is
required:

```cpp
struct ProjectIdTag;
struct TopicIdTag;
struct PageIdTag;
struct EdgeIdTag;
struct OccurrenceIdTag;
struct JobIdTag;

template <typename Tag>
class Id {
  public:
    explicit Id(std::string value);
    const std::string& value() const;
    bool empty() const;
};

using ProjectId = Id<ProjectIdTag>;
using TopicId = Id<TopicIdTag>;
using PageId = Id<PageIdTag>;
using EdgeId = Id<EdgeIdTag>;
using OccurrenceId = Id<OccurrenceIdTag>;
using JobId = Id<JobIdTag>;
```

Define time as an injected port:

```cpp
class Clock {
  public:
    virtual ~Clock() = default;
    virtual std::chrono::system_clock::time_point now() const = 0;
};
```

Enums should represent project meaning:

- `TopicProvenanceKind`
- `ExpansionStatus`
- `ExtractionState`
- `RelationshipKind`
- `PageIdentityStatus`

Provide parse functions that return an error for unknown strings:

```cpp
Result<TopicProvenanceKind, ValidationError> parseProvenanceKind(
        std::string_view value);
```

Do not silently fall back to an origin, direct URL, or completed state when an
imported enum is unknown.

### Test Contract

- Valid IDs preserve their exact opaque value.
- Empty IDs are rejected by the parser or higher-level validator.
- IDs of different entity types do not implicitly convert.
- A fixed test clock returns a deterministic timestamp.
- Every enum parser rejects an unknown token with a validation error.
- Every accepted enum token round-trips to its stable string.

## Checkpoint 2.2: Project And Graph Model

### Code To Write

Create value types for the entities in [project-format.md](../project-format.md):

- `TopicNode`
- `PageNode`
- `TopicEdge`
- `PageOccurrence`
- `NavigationState`
- `ExtractionMetadata`
- `ProjectSettings`
- `Project`

Use keyed containers internally to make uniqueness visible:

```cpp
struct Project {
    SchemaVersion schemaVersion;
    ProjectId id;
    std::string title;
    std::chrono::system_clock::time_point createdAt;
    std::chrono::system_clock::time_point updatedAt;
    TopicId originTopicId;
    TopicId activeTopicId;
    ProjectSettings settings;

    std::unordered_map<TopicId, TopicNode, IdHash> topics;
    std::unordered_map<PageId, PageNode, IdHash> pages;
    std::unordered_map<EdgeId, TopicEdge, IdHash> topicEdges;
    std::unordered_map<OccurrenceId, PageOccurrence, IdHash> occurrences;
    std::unordered_map<std::string, PageId> pageIdsByIdentityKey;
    NavigationState navigation;

    std::uint64_t revision = 1;
};
```

Portable JSON may serialize these maps as arrays in a later stage. Do not let
the JSON representation dictate the in-memory model.

Keep these operations out of `Project` until there is a proven need:

- URL parsing.
- OpenSERP response mapping.
- Filesystem writes.
- SSE publication.
- Drift calculation.

### Test Contract

- A project with a valid origin and active topic validates.
- The origin has no parent.
- A project with no origin or more than one origin fails validation.
- A missing active topic fails validation.
- Duplicate entity IDs fail validation or are impossible by construction.
- Duplicate `identityKey` values are rejected.
- Every occurrence refers to a topic and page that exist.
- Two occurrences may refer to the same page from different engines.
- Re-rooting changes `activeTopicId` and navigation history but never
  `originTopicId`.

## Checkpoint 2.3: URL And Page Identity

### Code To Write

Define domain-facing identity types:

```cpp
enum class PageIdentityStatus {
    direct,
    googleRedirectFallback,
    importedUnknown,
};

struct PageIdentity {
    std::string key;
    std::optional<std::string> canonicalUrl;
    PageIdentityStatus status;
};

class PageKeyResolver {
  public:
    virtual ~PageKeyResolver() = default;
    virtual Result<PageIdentity, IdentityError> resolve(
            const SearchResultIdentity& result) const = 0;
};
```

Implement the pure infrastructure helpers:

```cpp
struct UrlParts {
    std::string scheme;
    std::string host;
    std::optional<std::uint16_t> port;
    std::string path;
    std::string query;
    std::string fragment;
};

Result<UrlParts, IdentityError> parseUrl(std::string_view value);
Result<PageIdentity, IdentityError> canonicalizeDirectUrl(
        const UrlParts& parts);
PageIdentity makeGoogleRedirectIdentity(const SearchResultIdentity& result);
```

Use libcurl's URL parser or another already approved parser. Do not hand-split
URLs on `?`, `#`, and `:` because encoded delimiters and malformed input will
break identity.

### Code Steps

1. Parse scheme, host, port, path, query, and fragment.
2. Accept only supported HTTP and HTTPS schemes.
3. Lowercase the scheme and host.
4. Remove an HTTP port `80` or HTTPS port `443` when it is the default.
5. Remove the fragment from identity.
6. Parse query parameters in order while preserving meaningful duplicates.
7. Remove complete tracking parameters such as `utm_*`, `gclid`, and the
   configured session identifiers.
8. Preserve all other query parameters and their encoding.
9. Detect known Google `/goto` results before direct canonicalization.
10. Build fallback identity from domain, display URL, and normalized title.
11. Set fallback results to `googleRedirectFallback`, with no extractable
    destination.

### Test Contract

```text
https://example.com/a#section -> https://example.com/a
https://EXAMPLE.com:443/a -> https://example.com/a
https://example.com/a?utm_source=x -> https://example.com/a
https://example.com/a?id=7 -> https://example.com/a?id=7
google.com/goto?... -> stable google_redirect_fallback key
```

Also test:

- Two URLs differing only by fragment create one identity.
- Two URLs differing only by tracking parameters create one identity.
- Reordered meaningful query parameters follow one explicit policy.
- Direct Bing and DuckDuckGo URLs resolve as `direct`.
- A redirect fallback cannot be marked extractable.
- Malformed input returns an identity error rather than an empty key.

## Checkpoint 2.4: Topic Candidate Pipeline

### Code To Write

Create one candidate type and three focused components:

```cpp
struct TopicCandidate {
    std::string label;
    TopicProvenance provenance;
    std::optional<std::string> sourceFeatureId;
};

class TopicNormalizer {
  public:
    static Result<std::string, ValidationError> normalizeLabel(
            std::string_view label);
    static std::vector<TopicCandidate> deduplicate(
            std::span<const TopicCandidate> candidates);
};

class CandidateExtractor {
  public:
    static std::vector<TopicCandidate> fromFeatures(
            std::span<const SerpTopicFeature> features,
            TopicId sourceTopicId);
    static std::vector<TopicCandidate> fromTitles(
            std::span<const SearchResultTitle> results,
            TopicId sourceTopicId);
};

class CandidateMerger {
  public:
    static std::vector<TopicCandidate> merge(
            std::span<const TopicCandidate> structured,
            std::span<const TopicCandidate> titleBased,
            std::size_t limit);
};
```

These names are illustrative. Keep the responsibilities even if local naming
changes.

### Code Steps

1. Normalize label whitespace and Unicode.
2. Compare candidates by a normalized deduplication key.
3. Retain provenance for every input that contributed to a candidate.
4. Place structured SERP suggestions before title heuristics.
5. Apply an explicit merge rule when the same normalized label has multiple
   provenance records.
6. Apply the suggestion limit after deduplication, not before.
7. Do not call the search provider from any candidate function.

### Test Contract

- Exact duplicates collapse.
- Case, surrounding whitespace, and repeated internal whitespace do not create
  duplicates.
- Structured suggestions sort before title heuristics.
- Duplicate provenance is retained or merged according to one documented rule.
- The limit counts unique normalized labels.
- Empty labels are rejected or discarded with a recorded reason.
- Input order is stable where rank is otherwise equal.

## Checkpoint 2.5: Lexical Similarity

### Code To Write

Create:

```cpp
class TextNormalizer {
  public:
    static Result<std::string, ValidationError> normalize(std::string_view text);
};

struct SimilarityScore {
    double value;
    std::size_t tokenMatches;
    std::size_t tokenCount;
    std::size_t ngramMatches;
    std::size_t ngramCount;
};

// Implements the RelevanceScorer port (docs/code-flow.md).
class LexicalScorer {
  public:
    Result<SimilarityScore, ValidationError> score(
            std::string_view originText,
            std::string_view topicText) const;
};
```

Use `utf8proc` for Unicode normalization and case folding. Do not lowercase
UTF-8 byte sequences manually.

Recommended baseline:

1. Apply NFKC normalization and case folding.
2. Split on Unicode separators and punctuation.
3. Keep language characters and numbers as tokens.
4. Build a character trigram set from the normalized text.
5. Compare token sets and trigram sets with Dice similarity.
6. Combine them as `0.6 * tokenScore + 0.4 * trigramScore`.

The similarity algorithm is an implementation detail behind
`RelevanceScorer`, but once chosen its weights and edge behavior must be tested
and recorded in `docs/architecture.md`. `originText` is always the immutable
origin's search text, never the active (re-rooted) topic.

### Test Contract

- Identical normalized text scores `1.0`.
- Completely unrelated non-empty text scores near `0.0`.
- Accent and case differences normalize consistently.
- CJK text still produces useful trigrams even without spaces.
- Empty input returns an explicit validation error, not `NaN`.
- An empty intersection returns `0.0`, not a division fault.
- The score is clamped to `0.0..1.0`.

## Checkpoint 2.6: Drift Score

### Code To Write

Create a pure calculator with an explainable result:

```cpp
struct DriftScore {
    double total;
    double hopContribution;
    double similarityContribution;
    int hops;
    double similarity;
};

Result<DriftScore, ValidationError> computeDrift(
        int hops,
        double similarity);
```

Use the accepted formula:

```text
total = 100 * (0.6 * hops / (hops + 3) + 0.4 * (1 - similarity))
hops  = depth of the topic in the parentTopicId tree (origin = 0), ADR 0013
```

Separate:

- Distance calculation from the immutable origin.
- Text normalization.
- Similarity scoring.
- Formula combination.
- Public presentation rounding.

### Test Contract

- Origin with similarity `1.0` produces `0`.
- Origin with similarity `0.0` produces `40`.
- More hops increase the score for equal similarity.
- A lower similarity increases the score for equal hops.
- Re-rooting does not alter origin distance.
- Negative hops or out-of-range similarity return a validation error.
- Results are clamped to `0..100`.

## Checkpoint 2.7: Project Validation

### Code To Write

Create a validator that returns structured findings:

```cpp
enum class ValidationCode {
    missingRequiredField,
    duplicateId,
    duplicatePageIdentity,
    missingReference,
    invalidOrigin,
    invalidActiveTopic,
    invalidNavigation,
    invalidExtractionState,
    unsupportedSchemaVersion,
};

struct ValidationFinding {
    ValidationCode code;
    std::string path;
    std::string message;
};

struct ValidationResult {
    std::vector<ValidationFinding> findings;
    bool ok() const;
};

ValidationResult validateProject(const Project& project);
```

Validation must remain separate from graph mutation and JSON parsing.

### Validator Checks

- Required IDs, labels, timestamps, and settings exist.
- Entity IDs are unique.
- Page identity keys are unique.
- Every graph and navigation reference exists.
- Exactly one immutable origin exists.
- The active topic exists.
- Navigation paths contain existing topics.
- Extracted content appears only when extraction state is `complete`.
- The schema version is supported.
- Drift values, if present in an import, are not trusted as authority.

### Verification

Tag domain and pure-identity tests with the `domain` label:

```powershell
ctest --preset x64-debug --output-on-failure -L domain
```

On Linux or remote Linux, use the native preset:

```bash
ctest --preset linux-x64-gcc-debug --output-on-failure -L domain
```

Expected:

```text
100% tests passed
```

Also search for forbidden dependencies:

```powershell
rg -n "httplib|curl|nlohmann|fstream|filesystem|openserp|react" src/domain
```

The same `rg` command applies on Linux; run it from the Linux checkout.

The command should find no implementation dependency. A comment or port name
can be reviewed case by case.

## Stage 2 Review

Explain in your journal:

- Why page identity is separate from a page object.
- Why the origin is immutable.
- Why the score is recomputed instead of trusted from an imported file.
- Which functions are pure and which will later perform I/O.
- Why URL parsing is infrastructure even when it has no network effect.
- Which candidate provenance merge rule you chose and where it is tested.

## Gate

- Domain and identity tests pass without network access.
- Graph invariants are tested individually.
- Empty and invalid inputs never produce `NaN`, dangling references, or silent
  defaults.
- Domain source has no HTTP, OpenSERP DTO, filesystem, or React dependency.
- You can name the owner of identity, candidate merging, similarity, drift, and
  validation.
