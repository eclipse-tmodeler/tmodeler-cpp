# Changelog

## 2.0.0 — aligned with the Kotlin version

- Same names and same behaviour as TModeler Kotlin, checked by a common set of test cases (`tests-communs/cas.json`).
- Rules: `check`, `notNull`, `unique` (one or several fields), `onDelete` applied by TModeler.
- Queries: automatic merge of 2 to 5 models, `calc`, `count`, `distinct`, intervals, `update` and `delete` by filter, `atomic`.
- `TFlow` and `TFlowX`, `TGate`, `TMirror`, media and encrypted fields.
- Qt adapter: `TFlowViewModel`, and lists that redraw only the rows that changed. New example in `examples/qt`.
- `find_package(TModeler 2.0)`, and `TMODELER_SYSTEM_SQLITE` to link an external SQLite.
- Synchronization, notifications, security and AI are extension points, off by default.
- **Breaking**: a new local database is needed, keys are `std::int64_t`, `getValue()` gives a `Tany`. See `docs/guide.md`, "From 1.0.0 to 2.0.0".

## 1.0.0 — first public C++ release
