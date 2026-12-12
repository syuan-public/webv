# HTTP And SSE API

## Transport

- Base URL: `http://127.0.0.1:{random-port}/api`
- Container base URL after host publication: `http://127.0.0.1:7080/api`.
- Content type: `application/json` except SSE.
- Time format: RFC 3339 UTC.
- IDs: opaque UUID strings.
- CORS: same-origin only.
- Authentication: an HttpOnly, SameSite=Strict local session cookie established
  during startup.

The launch flow opens a URL containing a short-lived startup secret. The server
validates it, sets the local session cookie, and redirects to a clean URL. REST
and SSE requests without the cookie return `401`. The read-only `GET /health`
route is the only unauthenticated API exception.

The container does not replace this exchange. Its startup profile suppresses
browser launch inside the container but still requires the documented local
launch route before protected REST or SSE access is available.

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

Stable error categories include `validation_error`, `not_found`, `conflict`,
`unauthorized`, `openserp_unavailable`, `openserp_failed`, `job_cancelled`,
`schema_unsupported`, and `internal_error`.

Upstream engine codes may be retained in `details.engineErrors` but must not
replace the public error category.

## Endpoints

### Health And Settings

| Method | Path | Purpose |
| --- | --- | --- |
| `GET` | `/health` | Local service health |
| `GET` | `/openserp/status` | Health, readiness, and engines |
| `GET` | `/settings` | Global defaults and merged capabilities |
| `PUT` | `/settings` | Update global search and density settings |

`GET /health` returns the local service version and readiness. OpenSERP status
reports what the configured upstream currently supports without making the
local service unavailable.

### Projects

| Method | Path | Purpose |
| --- | --- | --- |
| `POST` | `/projects` | Create a project and origin topic |
| `GET` | `/projects/{projectId}` | Read a complete project snapshot |
| `PATCH` | `/projects/{projectId}` | Rename a project |
| `POST` | `/projects/import` | Validate and open a portable snapshot |
| `GET` | `/projects/{projectId}/export` | Produce canonical portable JSON |
| `DELETE` | `/projects/{projectId}` | Close an open project session |

Creating a project does not automatically expand the origin topic unless the
request explicitly sets `expandOrigin=true`.

### Topics And Expansion

| Method | Path | Purpose |
| --- | --- | --- |
| `POST` | `/projects/{projectId}/topics` | Create a manual topic |
| `PATCH` | `/projects/{projectId}/topics/{topicId}` | Rename a topic label |
| `POST` | `/projects/{projectId}/expansions` | Queue topic expansion |
| `POST` | `/projects/{projectId}/reroot` | Change active focus |

Expansion request:

```json
{
  "topicId": "uuid",
  "searchText": "event sourcing",
  "engines": ["google", "bing", "duckduckgo"],
  "mode": "balanced",
  "language": "EN",
  "region": null,
  "resultLimit": 10,
  "suggestionLimit": 5
}
```

Successful queueing returns `202`:

```json
{
  "jobId": "uuid",
  "projectId": "uuid",
  "topicId": "uuid",
  "status": "queued"
}
```

Reroot request:

```json
{
  "topicId": "uuid",
  "expectedProjectRevision": 17
}
```

`expectedProjectRevision` detects stale browser state. A mismatch returns
`409 conflict` with the current revision.

### Extraction

| Method | Path | Purpose |
| --- | --- | --- |
| `POST` | `/projects/{projectId}/pages/{pageId}/extract` | Queue Markdown extraction |

The response uses the same `202` job envelope as expansion. Redirect-only
Google results return `409 invalid_page_identity` and do not call extraction.

### Jobs

| Method | Path | Purpose |
| --- | --- | --- |
| `GET` | `/jobs/{jobId}` | Read current job state |
| `DELETE` | `/jobs/{jobId}` | Request cancellation |

Job states are `queued`, `running`, `completed`, `failed`, `cancelled`, and
`interrupted`. Jobs in progress when the service restarts become `interrupted`.

## Server-Sent Events

`GET /events` opens one workspace-wide SSE stream. Each event includes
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
- `expansion.progress`
- `expansion.completed`
- `expansion.failed`
- `expansion.cancelled`
- `page.extraction.started`
- `page.extraction.completed`
- `page.extraction.failed`
- `project.updated`

Events are emitted in project-revision order. If the connection is lost, the UI
reloads open project snapshots and then resumes accepting events. V1 does not
promise durable event replay.

## Partial Results

If at least one engine succeeds, the expansion completes and
`details.failedEngines` records the others. If all engines fail, the job fails
without applying partial graph nodes. Duplicate expansion requests with the same
topic and search settings return the existing active job or completed result
unless `forceRefresh=true`.
