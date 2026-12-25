# HTTP And SSE API

## Transport

- Base URL: `http://127.0.0.1:{random-port}/api`. Every route in this
  document, including health and SSE, is relative to `/api`.
- Container base URL after host publication: `http://127.0.0.1:7080/api`.
- Content type: `application/json` except SSE.
- Time format: RFC 3339 UTC.
- IDs: opaque UUID strings.
- CORS: same-origin only.
- Host check: requests whose `Host` header is not the public base URL
  authority or the bound loopback authority return `403 forbidden` before
  routing ([ADR 0008](adr/0008-session-launch-and-local-hardening.md)).
- Authentication: an HttpOnly, `SameSite=Strict`, `Path=/` cookie named
  `webv_session_<public-port>`.

## Session Launch

| Method | Path | Purpose |
| --- | --- | --- |
| `GET` | `/session/launch?secret={startupSecret}` | Exchange the startup secret for a session |
| `POST` | `/session/logout` | Revoke the session and clear the cookie |

At startup the service generates a random startup secret. It is single-use and
expires 300 seconds after startup. A valid launch request sets the session
cookie and returns `303` with `Location: /`. An invalid, used, or expired
secret returns `401 unauthorized`.

Native launches open the launch URL in the default browser. With
`--no-browser` (container, remote Linux, dev), or when no browser opens, the
service prints the launch URL once to standard output and never writes it to log
files.

REST and SSE requests without a valid session return `401`. `GET /api/health`
and the launch route are the only unauthenticated routes under `/api`. Static
files such as `GET /` need no session, because they hold no user data; they are
still subject to the `Host` check. Sessions last until
logout or service exit. `POST /api/session/logout` returns `204`.

## Common Error Shape

```json
{
  "error": {
    "code": "validation_error",
    "message": "The requested topic does not exist.",
    "requestId": "uuid",
    "details": {}
  }
}
```

Stable error categories and their HTTP status:

| Code | HTTP status | Meaning |
| --- | --- | --- |
| `validation_error` | 400 | Malformed body, unknown engine, out-of-range value |
| `unauthorized` | 401 | Missing, invalid, used, or expired session or startup secret |
| `forbidden` | 403 | Rejected `Host` header |
| `not_found` | 404 | Unknown project, topic, page, or job |
| `conflict` | 409 | `expectedProjectRevision` mismatch; `details.currentRevision` is set |
| `invalid_page_identity` | 409 | Extraction requested for a non-extractable identity |
| `schema_unsupported` | 422 | Import of an unsupported or future schema version |
| `openserp_failed` | 502 | OpenSERP answered with an error for every queried engine |
| `openserp_unavailable` | 503 | OpenSERP could not be reached |
| `internal_error` | 500 | Unexpected failure |
| `job_cancelled` | none | Terminal job error only; appears in job state and events |

`openserp_failed` and `openserp_unavailable` usually reach the client as a
failed job rather than an HTTP response, because expansion and extraction run
as jobs.

Per-engine failures are reported in `details.failedEngines`, an array of
`{ "engine", "language", "code", "message" }`. Upstream engine codes never
replace the public error category.

## Endpoints

### Health And Settings

| Method | Path | Purpose |
| --- | --- | --- |
| `GET` | `/health` | Local service health (unauthenticated) |
| `GET` | `/openserp/status` | Health, readiness, and engines |
| `GET` | `/settings` | Global defaults and merged capabilities |
| `PUT` | `/settings` | Update global search, language, density, and extraction defaults |

`GET /api/health` returns the local service version and readiness. OpenSERP
status reports what the configured upstream currently supports without making
the local service unavailable.

Global settings use the same fields as project settings
([project-format.md](project-format.md#settings)). After a fresh install the
default `languages` is `["EN"]`.

### Projects

| Method | Path | Purpose |
| --- | --- | --- |
| `POST` | `/projects` | Create a project and origin topic (`201`) |
| `GET` | `/projects/{projectId}` | Read a project snapshot without page content |
| `PATCH` | `/projects/{projectId}` | Rename a project or update its settings |
| `POST` | `/projects/import` | Validate and open a portable snapshot (`201`) |
| `GET` | `/projects/{projectId}/export` | Produce canonical portable JSON with page content |
| `POST` | `/projects/{projectId}/saved` | Acknowledge a successful user save (`204`) |
| `DELETE` | `/projects/{projectId}` | Close an open project session (`204`) |

Creating a project does not automatically expand the origin topic unless the
request explicitly sets `expandOrigin=true`.

`PATCH /projects/{projectId}` body: `{ "title"?, "settings"?,
"expectedProjectRevision" }`.

Save acknowledgement body: `{ "projectRevision": 18 }`. The service compacts
the recovery journal to that revision and marks the project clean when no
later revision exists ([ADR 0009](adr/0009-live-project-state-and-recovery.md)).

### Topics And Expansion

| Method | Path | Purpose |
| --- | --- | --- |
| `POST` | `/projects/{projectId}/topics` | Create a manual topic (`201`) |
| `PATCH` | `/projects/{projectId}/topics/{topicId}` | Rename a topic label |
| `POST` | `/projects/{projectId}/expansions` | Queue topic expansion (`202`) |
| `POST` | `/projects/{projectId}/reroot` | Change active focus |

Expansion request:

```json
{
  "topicId": "uuid",
  "searchText": "event sourcing",
  "forceRefresh": false,
  "overrides": {
    "engineTiers": {
      "main": ["google"],
      "secondary": ["bing", "duckduckgo"],
      "backup": ["baidu", "yandex", "ecosia"]
    },
    "languages": ["EN"],
    "mode": "balanced",
    "region": null,
    "resultLimit": 10,
    "suggestionLimit": 5
  }
}
```

`overrides` and each field in it are optional; omitted fields use the project
settings. Engines are searched as a tiered cascade, once per language
([ADR 0011](adr/0011-engine-tiers-and-languages.md)). Unknown engines, more than
3 languages, or an engine listed in two tiers return `400 validation_error`.

Successful queueing returns `202`:

```json
{
  "jobId": "uuid",
  "projectId": "uuid",
  "topicId": "uuid",
  "status": "queued"
}
```

A project runs at most 2 expansions at once; further jobs remain `queued` in
submission order ([ADR 0010](adr/0010-project-mutation-strand.md)).

Reroot request:

```json
{
  "topicId": "uuid",
  "expectedProjectRevision": 17
}
```

`expectedProjectRevision` detects stale browser state. It is required on
commands that change or remove existing state: re-root, project and topic
rename, settings updates, and future deletions. A mismatch returns
`409 conflict` with `details.currentRevision`. Additive commands (expansion,
extraction, manual topic creation) do not carry it.

### Pages

| Method | Path | Purpose |
| --- | --- | --- |
| `POST` | `/projects/{projectId}/pages/{pageId}/extract` | Queue Markdown extraction (`202`) |
| `GET` | `/projects/{projectId}/pages/{pageId}/content` | Read extracted Markdown |

Extraction uses the same `202` job envelope as expansion. A page whose
`identityStatus` is not `direct` returns `409 invalid_page_identity` and does
not call OpenSERP. Content larger than the project's `maxExtractionBytes`
leaves the page in extraction state `too_large`.

Content response:

```json
{
  "pageId": "uuid",
  "format": "markdown",
  "content": "# Example page",
  "contentBytes": 15
}
```

Pages without complete extraction return `404 not_found`.

### Jobs

| Method | Path | Purpose |
| --- | --- | --- |
| `GET` | `/jobs/{jobId}` | Read current job state |
| `DELETE` | `/jobs/{jobId}` | Request cancellation (`202`) |

Job states are `queued`, `running`, `completed`, `failed`, `cancelled`, and
`interrupted`. Jobs in progress when the service restarts become `interrupted`;
they are not resumed.

## Server-Sent Events

`GET /api/events` opens one workspace-wide SSE stream. Each event includes
`projectId` so the browser can route it to the correct project tab.

Example:

```text
event: expansion.completed
id: event-uuid
data: {"projectId":"p1","jobId":"j1","topicId":"t1","projectRevision":18,"patch":{}}
```

Event types:

- `expansion.queued`
- `expansion.started`
- `expansion.progress`: `{ completedSearches, plannedSearches }`, emitted
  after each engine and language search finishes
- `expansion.completed`
- `expansion.failed`
- `expansion.cancelled`
- `page.extraction.started`
- `page.extraction.completed`
- `page.extraction.failed`
- `project.updated`

Every event carries `projectRevision`. Events that mutate the project
(`expansion.completed`, `page.extraction.completed`, `project.updated`) carry
the new revision; all others carry the current revision unchanged. Per project,
events are published in mutation-strand order. If the connection is lost, the
UI reloads open project snapshots and then resumes accepting events. V1 does
not promise durable event replay.

## Partial Results

If at least one queried engine succeeds, the expansion completes and
`details.failedEngines` records the others. If every queried engine fails, the
job fails without applying partial graph nodes. Duplicate expansion requests
with the same topic, search text, and effective settings return the existing
active job or the latest completed job unless `forceRefresh=true`.
