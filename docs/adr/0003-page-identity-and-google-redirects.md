# 0003: Page Identity And Google Redirects

- Status: Accepted
- Date: 2026-12-04

## Context

Live OpenSERP probes showed that some Google results use `google.com/goto`
redirects. Extracting one returned Google's verification page rather than the
destination. Direct Bing and DuckDuckGo links were usable.

## Decision

Use normalized direct URLs when available. For known Google redirects, create a
marked fallback identity from domain, display URL, and normalized title.
Fallback identities can merge repeated results but cannot trigger automatic
extraction.

## Consequences

- Repeated Google redirect results do not create uncontrolled duplicates.
- A redirect result may not merge with a direct URL result for the same page.
- The UI must communicate why extraction is unavailable.
- Future upstream improvements can add a direct-URL resolver behind the same
  `PageKeyResolver` port.
