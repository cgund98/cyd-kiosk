# Proposals

A proposal argues for a change before the code exists. It records what was
considered, what was chosen, and why, at one point in time.

Proposals are not documentation. Nothing here is assumed to match the code. Once
a change lands, the result goes into `docs/` and the proposal stays as a
record of the decision. Do not edit a proposal to track the code as it moves;
write the docs instead.

## Layout

One directory per proposal, numbered in the order they were written:

```text
docs/proposals/
├── README.md
├── template/
│   └── proposal.md
└── 0001_client_server/
    ├── proposal.md
    └── architecture.md
```

The directory name is `NNNN_short_slug`, zero-padded to four digits. Take the
next free number. `proposal.md` is the entry point. Put supporting material next
to it: diagrams, an API sketch, a migration plan, measurements. Name those files
for what they hold.

## The proposal file

Start from [template/proposal.md](template/proposal.md) and keep its headings
unless a section genuinely does not apply. Delete the ones that do not.

A proposal states:

- The problem, in concrete terms. What is wrong or missing today.
- The options considered, and the trade-off for each.
- The recommendation, and what it costs.
- How you would know it worked.
- What is out of scope.

## Lifecycle

1. **Draft.** The proposal is under discussion. Expect edits.
2. **Accepted.** The decision is made. Further changes to the code go into the
   docs, not back into this proposal.
3. **Implemented.** Fold the outcome into `docs/`. Add a line at the top of
   the proposal saying where it landed, for example
   `Implemented in [Configuration](../reference/configuration.md).`
4. **Superseded.** A later proposal replaces it. Link forward to the new one.

Record the status in a line under the title. Do not delete old proposals; they
explain why the code looks the way it does.

## Why they stay out of the book

The book renders only the pages listed in `docs/SUMMARY.md`, and no proposal is
listed there. A proposal is history. If it sat next to the current pages, the
reader would have to work out which one describes the code today.

The link checker (`make docs-check`) skips this directory on purpose. A proposal
may point at a file that has since moved, and that should not fail CI.

One side effect of `docs/` being the book source: mdBook copies non-markdown
files from it into the built book. Keep images and attachments in a proposal
small, or link to them at their source instead.
