# esp-modbus-wb — upstream provenance

| Field | Value |
|--------|--------|
| Upstream URL | https://github.com/espressif/esp-modbus |
| Tag | v2.1.4 |
| Commit | `bdf12b5b49ddb6b82f59f55f97b0bde03f4e8b9d` |
| Registry component (espressif/esp-modbus @ 2.1.4) hash | `26a64a9531b5e15a1bbdb9064f2f8715df5b150bfb821dd493174a5aa7566bf8` |
| License | Apache-2.0 (`LICENSE`); original copyright headers in sources preserved |

## Copied paths (byte-identical to upstream at the commit above)

- `CMakeLists.txt`
- `Kconfig`
- `idf_component.yml`
- `linker.lf`
- `LICENSE`
- `README.md`
- `modbus/` (entire tree referenced by `CMakeLists.txt`)

## Omitted paths (not required to build the component)

- `examples/`
- `test_apps/`
- `docs/`
- `.github/`, `.gitlab/`, `.gitlab-ci.yml`
- CI / pytest: `.build-test-rules.yml`, `.idf_build_apps.toml`, `.idf_ci.toml`, `conftest.py`, `pytest.ini`, `.pre-commit-config.yaml`
- `tools/` (not referenced by `CMakeLists.txt`)
- Legacy root: `component.mk`, `.gitignore`

## Local files (not in upstream)

| Path | Purpose |
|------|---------|
| `.gitattributes` | `* -text` — deterministic LF checkout |
| `UPSTREAM.md` | This file |

## Local modifications

| Stage | Description |
|-------|-------------|
| H1 | none — vendor copy only; double-inclusion prevented in project `CMakeLists.txt` (`EXCLUDE_COMPONENTS`) and `main/CMakeLists.txt` (`BUILD_COMPONENTS` check) |

## Verify copy against upstream

From repo root (`LVGL_wirenboard`), with upstream clone at `.research/esp-modbus-v2.1.4` (gitignored):

```powershell
$u = ".research/esp-modbus-v2.1.4"
$c = "components/esp-modbus-wb"
$paths = "CMakeLists.txt","Kconfig","idf_component.yml","linker.lf","LICENSE","README.md","modbus"
foreach ($p in $paths) { git diff --no-index "$u/$p" "$c/$p" }
# Expect no output. Only extra files under $c: .gitattributes, UPSTREAM.md
```

Or fresh clone:

```powershell
git clone --depth 1 --branch v2.1.4 https://github.com/espressif/esp-modbus .research/esp-modbus-verify
# compare same paths as above
```