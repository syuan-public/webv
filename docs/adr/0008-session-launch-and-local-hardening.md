# 0008: Session Launch And Local Request Hardening

- Status: Accepted
- Date: 2026-12-12

## Context

The startup-secret exchange (architecture, ADR 0007) had no named route, no
expiry, and no delivery channel when no browser can be opened. The container
starts with `--no-browser` and the manual forbids logging the secret, so a
container user had no way to obtain a session. The loopback service also had
no defence against DNS rebinding, no logout, and no defined dev-server flow.

## Decision

- The launch route is `GET /api/session/launch?secret=<startup-secret>`. A valid
  secret creates a session, sets the session cookie, and answers `303` to `/`
  so the secret leaves the address bar and history.
- The startup secret is single-use and expires 300 seconds after startup.
  After it is used or expired, a new session requires restarting the service.
- When the service does not open a browser (`--no-browser`, container, dev),
  it prints the launch URL exactly once to standard output. It is never
  written to log files or structured log sinks. This is the one permitted
  disclosure; single use and expiry bound its exposure in `docker logs`.
- The service has a public base URL: `--public-base-url`, defaulting to
  `http://127.0.0.1:<bound-port>`. Compose sets it to
  `http://127.0.0.1:${WEBV_PORT:-7080}`; Vite dev sets it to the dev-server
  origin. The printed launch URL, the allowed `Host` values, and the cookie
  name are derived from it.
- Requests whose `Host` header is not the public base URL authority or the
  bound loopback authority are rejected with `403 forbidden` before routing.
  This only checks inbound requests; outbound OpenSERP or other search-provider
  calls are unaffected.
- The cookie is `webv_session_<public-port>`, HttpOnly, `SameSite=Strict`,
  `Path=/`. The port in the name keeps concurrent instances on one host from
  overwriting each other, since browsers do not isolate cookies by port.
- Sessions live in memory until logout or service exit.
  `POST /api/session/logout` revokes the session and clears the cookie.
- Dev mode uses the same flow through the Vite proxy, which forwards `/api`
  without rewriting `Host`.

## Alternatives Considered

- A fixed container secret or unauthenticated launcher route: rejected; any
  local process could obtain a session.
- Writing the secret to a file in the data volume: rejected; requires
  `docker exec` or volume inspection and adds a second disclosure channel.
- A 60-second expiry: rejected as too short for a user starting the container
  and switching to a browser.

## Consequences

- The container becomes usable from a browser once Stage 1 lands this route.
- Anyone who can read the container's stdout within 300 seconds of startup and
  before the user signs in can claim the session.
- Compose and the Vite config must pass `--public-base-url` (tracked as build
  follow-up work).
