# Stage 4: Live OpenSERP Adapter

## Outcome

Implement a real `SearchProvider` and `PageExtractor` without changing domain
rules or application orchestration:

```text
application SearchRequest
  -> OpenSerpClient request builder
  -> HttpTransport
  -> private OpenSERP DTO parser
  -> ResponseMapper
  -> domain SearchBatch
  -> existing expansion pipeline
```

OpenSERP DTO types remain private to `infrastructure/openserp`.

## Source Layout

Create:

```text
src/infrastructure/openserp/
  http_transport.hpp
  http_transport.cpp
  open_serp_client.hpp
  open_serp_client.cpp
  search_request_builder.hpp
  search_request_builder.cpp
  search_dto.hpp
  search_dto.cpp
  response_mapper.hpp
  response_mapper.cpp
  error_mapper.hpp
  error_mapper.cpp

src/infrastructure/extraction/
  open_serp_page_extractor.hpp
  open_serp_page_extractor.cpp

tests/contract/openserp/
  search_request_builder_test.cpp
  response_mapper_test.cpp
  error_mapper_test.cpp
  fake_http_transport_test.cpp

tests/fixtures/openserp/
  google-balanced.json
  bing-balanced.json
  duckduckgo-balanced.json
  partial-engine-failure.json
  malformed-response.json
  metadata.json
```

Tests at the application layer should include headers only through the port.
`search_dto.hpp` must not appear in `src/application`, `src/domain`, or `src/api`.

## Checkpoint 4.1: Transport Boundary

### Code To Write

Define a narrow transport interface:

```cpp
struct HttpRequest {
    std::string method;
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    std::optional<std::string> body;
    std::chrono::milliseconds timeout;
};

struct HttpResponse {
    int statusCode;
    std::string contentType;
    std::string body;
};

class HttpTransport {
  public:
    virtual ~HttpTransport() = default;
    virtual Result<HttpResponse, TransportError> send(
            const HttpRequest& request) = 0;
};
```

Implement one libcurl-backed transport. It should not know project IDs, graph
types, or SSE.

`OpenSerpClient` should depend on `HttpTransport`, not call libcurl directly.
This makes timeout, redirect, malformed response, and status-code tests
deterministic.

### Code Steps

1. Configure a base URL from settings, defaulting to
   `http://127.0.0.1:7000`.
2. Construct one curl handle per request or use a documented thread-safe handle
   strategy.
3. Apply connect and total timeouts.
4. Capture response status, content type, body, and transport errors.
5. Never log cookies, startup secrets, page content, or full sensitive request
   headers.
6. Reject non-HTTP(S) base URLs.
7. Keep the transport unaware of retry policy unless retries are explicitly
   handled by `OpenSerpClient`.

## Checkpoint 4.2: Search Request Builder

### Code To Write

Create a pure builder that returns a URL or a structured request:

```cpp
struct BuiltSearchRequest {
    std::string pathAndQuery;
    std::chrono::milliseconds timeout;
};

Result<BuiltSearchRequest, OpenSerpError> buildSearchRequest(
        const SearchRequest& request,
        const OpenSerpConfig& config);
```

Keep URL encoding in one helper. Do not concatenate unescaped user text.

### Test Contract

- Query text is URL-encoded exactly once.
- One request is built per engine tier step and language; engine names within
  a tier step are joined in tier order
  ([ADR 0011](../adr/0011-engine-tiers-and-languages.md)).
- `mode=balanced` is explicit when the project selects it.
- Each request carries exactly one language from the project's `languages`.
- A null region is omitted.
- Empty or whitespace-only search text is rejected with `validation_error`
  before transport.
- Limits are validated before transport.
- Result limits stay within the contract range.
- Timeout comes from configuration.
- Unsupported engine names fail before an HTTP request.

## Checkpoint 4.3: Private Response Parsing

### Code To Write

Define private DTOs for only the fields webv consumes:

```cpp
struct OpenSerpSearchEnvelope {
    std::optional<OpenSerpQuery> query;
    std::optional<OpenSerpMeta> meta;
    std::vector<OpenSerpResultDto> results;
    std::optional<OpenSerpFeaturesDto> features;
    std::vector<OpenSerpEngineErrorDto> engineErrors;
};
```

Use `nlohmann::json` in the DTO parser with its non-throwing parse
(`allow_exceptions = false`) and checked field access. Malformed input becomes
an `openserp_failed` error value ([ADR 0012](../adr/0012-error-values.md)).

Create focused mapper functions:

```cpp
SearchBatch mapSearchEnvelope(const OpenSerpSearchEnvelope& envelope);
std::vector<SearchPageResult> mapOrganicResults(
        std::span<const OpenSerpResultDto> results);
std::vector<SerpTopicFeature> mapSerpFeatures(
        const OpenSerpFeaturesDto& features);
```

### Code Steps

1. Parse JSON without exceptions. Duplicate-key handling for upstream
   responses follows the result of the open nlohmann-json research ticket.
2. Validate the top-level object shape.
3. Map organic results into domain page results.
4. Preserve engine, rank, title, URL/display URL, domain, and optional snippet.
5. Map structured people-also-ask or related features into topic candidates.
6. Put AI summaries and answer boxes into inspector content fields, not page
   nodes.
7. Ignore unknown result types, count them, and record one warning per
   batch with the count.
8. Do not throw out a batch because one optional snippet is missing.
9. Return a domain `SearchBatch`; never return a DTO from the adapter.

### Test Contract

- Organic fields map to the expected domain result.
- Missing optional snippet does not fail the whole batch.
- Engine and absolute rank are preserved.
- People-also-ask entries become structured suggestions.
- AI summaries and answer features do not become page nodes.
- Unknown result types are ignored, counted, and reported as one warning.
- Malformed JSON produces `openserp_failed`, not a crash.
- A response with no organic results is a valid empty batch unless upstream
  explicitly reports failure.

## Checkpoint 4.4: Errors, Partial Results, And Cancellation

### Code To Write

Map transport, status, and response errors into one internal taxonomy:

```cpp
enum class OpenSerpFailureCode {
    unavailable,
    timeout,
    unauthorized,
    rateLimited,
    malformedResponse,
    upstreamError,
    cancelled,
};

struct OpenSerpError {
    OpenSerpFailureCode code;
    bool retryable;
    std::string message;
    std::vector<EngineErrorDetail> failedEngines;
};
```

`ErrorMapper::toPublic()` maps this to the stable API categories from
[api.md](../api.md). Per-engine failures are reported in
`details.failedEngines`; they must not replace the public category.

### Code Steps

1. Treat one successful engine plus one failed engine as a partial success.
2. Preserve usable pages and warnings from successful engines.
3. Treat all-engine failure as an application failure with no graph mutation.
4. Map `401`, `429`, `500`, malformed JSON, timeout, and cancellation
   distinctly.
5. Preserve cancellation through the job runner so the final job state is
   `cancelled`, not `failed`.
6. Do not retry non-idempotent extraction blindly.
7. Log one request identifier and timings, not response bodies.

### Test Contract

- One engine succeeds and one fails: job completes with warnings.
- All engines fail: job fails and project revision is unchanged.
- Upstream `401` maps to `openserp_unavailable` or a more specific stable
  category recorded in the public contract.
- Upstream `429` maps to a retryable OpenSERP error.
- Upstream `500` preserves the engine detail.
- Malformed JSON becomes `openserp_failed`.
- Local timeout becomes a retryable failure.
- Cancellation becomes `cancelled`.

Use a fake `HttpTransport` or local fake HTTP server. Do not require Docker for
the deterministic failure tests.

## Checkpoint 4.5: Page Extraction

### Code To Write

Implement:

```cpp
class OpenSerpPageExtractor final : public PageExtractor {
  public:
    Result<ExtractedPage, ExtractionError> extract(
            const ExtractionRequest& request) override;
};
```

The application must reject a fallback identity before calling extraction.
Extraction owns request construction, transport, response parsing, size limits,
and error mapping.

Map extraction results to:

- `complete` with Markdown and metadata.
- `failed` for upstream or content failures.
- `blocked` when the upstream site refuses access. Non-direct identities never
  reach extraction; the API rejects them with `409 invalid_page_identity`.
- `too_large` when the content exceeds the project's `maxExtractionBytes`
  (default 2 MiB).

### Test Contract

- A direct URL stores Markdown, source URL, fetch time, and mode metadata.
- A fallback Google redirect is rejected before `HttpTransport::send`.
- Failed extraction becomes `failed` or `blocked`.
- Oversized content becomes `too_large`.
- A second extraction updates the existing page instead of creating a new one.
- Extracted content is present only in `complete` state.

## Recorded Contract Fixtures

Record sanitized OpenSERP responses for Google, Bing, DuckDuckGo, partial
failure, and malformed input.

Fixture rules:

- Remove cookies, tokens, personal data, and transient session IDs.
- Keep engine, rank, title, URL/display URL, domain, snippet, and relevant SERP
  features.
- Keep at least one partial-engine failure.
- Record the OpenSERP version and capture date in neighboring metadata.
- Treat fixtures as private adapter test data, not as a public API contract.

## Live Adapter Check

Run OpenSERP health:

```powershell
Invoke-RestMethod -Uri 'http://127.0.0.1:7000/health' -TimeoutSec 15
```

The same check in a Linux shell:

```bash
curl --fail --silent --show-error "${WEBV_OPENSERP_BASE_URL:-http://127.0.0.1:7000}/health"
```

Run the opt-in test on both targets. On Windows:

```powershell
$env:WEBV_OPENSERP_BASE_URL = 'http://127.0.0.1:7000'
ctest --preset x64-debug --output-on-failure -L live
```

The Compose `tests` service has no network, so that the normal suite cannot
depend on one. Run the live label from its image on the default Docker network
instead:

```powershell
docker compose build tests
docker run --rm --add-host host.docker.internal:host-gateway -e WEBV_OPENSERP_BASE_URL=http://host.docker.internal:7000 webv-tests:local ctest --preset docker-linux-x64-test -L live
```

Expected:

```text
100% tests passed
```

The live test must not be required for the normal contract suite.

## OpenSERP Addressing Contract

Configure OpenSERP only with `WEBV_OPENSERP_BASE_URL`. Validate that the value is
an HTTP or HTTPS base URL and do not add a second discovery or fallback rule.

- Native backend on the same host as OpenSERP:
  `http://127.0.0.1:7000`.
- Compose backend when OpenSERP runs on that Docker host:
  `http://host.docker.internal:7000` by default.
- Any backend when OpenSERP runs on another machine:
  `WEBV_OPENSERP_BASE_URL=http://<reachable-openserp-host>:7000`.

Compose maps `host.docker.internal` to the Docker host and keeps the published
OpenSERP port on host loopback. Inside the backend container,
`127.0.0.1:7000` means the backend container itself and is not the external
OpenSERP container.

A host cannot use its own `127.0.0.1:7000` to reach an OpenSERP instance on a
different machine. Run OpenSERP on the same host or provide a reachable base
URL. `host.docker.internal` is not a general
cross-machine address; it describes the Docker host used by that Compose
invocation.

The internal service bind is `0.0.0.0:7080` only because the image command
passes `--bind 0.0.0.0 --port 7080 --no-browser`. Compose publishes that port
strictly as `127.0.0.1:${WEBV_PORT:-7080}:7080`. This is local host publication,
not direct network exposure, and it makes no TLS claim.

## Redirect Inspection

```powershell
$text = [uri]::EscapeDataString('openserp github')
$json = Invoke-RestMethod -Uri "http://127.0.0.1:7000/google/search?text=$text&limit=10" -TimeoutSec 90
$json.results |
    Where-Object { $_.url -match '/goto' } |
    Select-Object -First 3 rank,title,domain,url
```

Expected webv behavior:

- The result may appear as a page node.
- Identity status is `google_redirect_fallback`.
- The inspector disables extraction.
- No Google verification page is stored as extracted content.

## Stage 4 Review

Search for boundary leaks:

```powershell
rg -n "OpenSerp|search_dto|results\\[|engineErrors" src/domain src/application src/api
```

Expect no private DTO dependency. Review `OpenSerpClient` for request building,
transport, mapping, retry, and logging mixed into one method. Split those
responsibilities if present.

## Gate

- Recorded adapter tests pass without network.
- Live smoke test passes with OpenSERP running.
- Partial and all-engine failures have distinct behavior.
- Fallback identity blocks extraction.
- No application or domain source includes private DTO types.
- No secret, cookie, or extracted content is logged.
