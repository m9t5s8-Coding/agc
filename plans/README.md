# AGC plans

This folder holds **non-runnable** design and roadmap material. Nothing here is
an example of working AGC code.

| File | Status | Purpose |
| --- | --- | --- |
| [`plan.ag`](plan.ag) | **Parse-only** | Syntax sketch for proposed features. It can be tokenized and parsed, but it is not semantically analysed and never builds an executable. |
| [`design-notes.md`](design-notes.md) | Historical | The original language design document, including many features that are not implemented. |
| [`TODO.md`](TODO.md) | Working notes | Implementation checklist and the current list of partial, no-op, and missing features. |

The runnable, feature-by-feature examples live in
[`../examples/README.md`](../examples/README.md). The current status labels are
defined in [`../docs/README.md`](../docs/README.md).

## Parse-only check

`plan.ag` is useful for checking parser coverage:

```sh
build/agc plans/plan.ag -I lib --parse-only
```

This command succeeds only if every construct in the sketch is syntactically
valid. It does **not** mean those features work at runtime. Constructs such as
traits, real `Result` / `Option`, `where` bounds, `box`, `spawn`, `async` /
`await`, channels, lambdas, and closures belong here until they are implemented
and moved into `examples/`.
