"""CI-only early gate: reject stale version literals before downloading Qt."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

def read(path):
    return (ROOT / path).read_text(encoding="utf-8")

def matches(path, pattern, expected_count=1):
    values = re.findall(pattern, read(path), re.MULTILINE)
    if len(values) != expected_count:
        raise SystemExit(f"VERSION_CHECK_FAIL {path}: expected {expected_count} version declarations, got {len(values)}")
    return values

version = matches("native/CMakeLists.txt", r"^project\(StudioPrompterEngineLab VERSION (\d+\.\d+\.\d+) LANGUAGES CXX\)$")[0]
checks = [
    ("native/src/main.cpp", r'setWindowTitle\(QStringLiteral\("Studio Prompter PRO 2\.0 — 개발용 v(\d+\.\d+\.\d+)"\)\)', 1),
    ("native/packaging/package_checks.py", r'^VERSION = "(\d+\.\d+\.\d+)"$', 1),
    ("native/packaging/package-windows.ps1", r"ProductVersion -ne '(\d+\.\d+\.\d+)'", 1),
    ("native/packaging/package-windows.ps1", r"StudioPrompter-EngineLab-(\d+\.\d+\.\d+)-windows-x64\.zip", 1),
    ("native/packaging/package-macos.sh", r"StudioPrompter-EngineLab-(\d+\.\d+\.\d+)-mac-arm64\.zip", 1),
    ("native/packaging/README_TEST.txt", r"^Studio Prompter PRO 2\.0 — ENGINE LAB v(\d+\.\d+\.\d+) ", 1),
    (".github/workflows/v2-native.yml", r"^\s*name: StudioPrompter-EngineLab-(\d+\.\d+\.\d+)-\$\{\{ matrix\.target \}\}$", 1),
]
for path, pattern, count in checks:
    for actual in matches(path, pattern, count):
        if actual != version:
            raise SystemExit(f"VERSION_CHECK_FAIL {path}: {actual} != CMake {version}")
print(f"VERSION_CHECK_PASS version={version} declarations={len(checks)+1}")
