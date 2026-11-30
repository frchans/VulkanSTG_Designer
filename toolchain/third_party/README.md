# Third-party dependencies

The vstg toolchain is deliberately dependency-light: the only third-party code
is a vendored, single-header copy of **nlohmann/json**, used internally by the
content validator and project scaffolder (and for JSON reporting). It is never
part of the installed public headers, so consumers of `vstg_toolchains` do not
link or include it.

## nlohmann/json

* **Version:** 3.11.3
* **Upstream:** <https://github.com/nlohmann/json>
* **Release:** <https://github.com/nlohmann/json/releases/tag/v3.11.3>
* **Files:** `nlohmann/json.hpp`, `nlohmann/LICENSE.MIT`
* **License:** MIT (see `nlohmann/LICENSE.MIT`)
* **Why vendored:** the tool must build offline and must not require system
  packages. `json.hpp` is a single self-contained header with no transitive
  dependencies.

### Updating

1. Download `json.hpp` from a newer release:
   `curl -L -o third_party/nlohmann/json.hpp https://github.com/nlohmann/json/releases/download/vX.Y.Z/json.hpp`
2. Replace `third_party/nlohmann/LICENSE.MIT` if the upstream license changed.
3. Update the version in this file.
4. Rebuild and run the full test suite (`ctest --output-on-failure`), then
   re-run `vstg validate` against the fixtures.
