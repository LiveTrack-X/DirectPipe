"""Check current release metadata, local document links and stale RNNoise claims.

This is a consistency guard, not a replacement for semantic source/doc review.
Published release records and historical plans are inventoried, not rewritten.
"""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
version = re.search(r"project\(DirectPipe VERSION ([0-9.]+)", (root / "CMakeLists.txt").read_text()).group(1)
errors = []
for name in ("host/CMakeLists.txt", "plugins/receiver/CMakeLists.txt"):
    if f'VERSION "{version}"' not in (root / name).read_text(encoding="utf-8"):
        errors.append(f"Version mismatch: {name}")
plugin = root / "com.directpipe.directpipe.sdPlugin"
manifest = json.loads((plugin / "manifest.json").read_text(encoding="utf-8"))
package = json.loads((plugin / "package.json").read_text(encoding="utf-8"))
lock = json.loads((plugin / "package-lock.json").read_text(encoding="utf-8"))
if (manifest["Version"], package["version"], lock["version"], lock["packages"][""]["version"]) != (version + ".0", version, version, version):
    errors.append("Stream Deck manifest/package/lock versions disagree")
if (root / "dist/release_body.md").read_bytes() != (root / f"dist/release_body_v{version}.md").read_bytes():
    errors.append("Current/versioned release bodies disagree")
for name, expression in (
        ("README.md", r"badge/version-v([0-9.]+)-"),
        ("CHANGELOG.md", r"^## \[([0-9.]+)\]"),
        ("docs/ReleaseNote.md", r"^## DirectPipe v([0-9.]+)"),
        ("docs/ARCHITECTURE.md", r"([0-9]+\.[0-9]+\.[0-9]+)"),
        ("docs/BUILDING.md", r"([0-9]+\.[0-9]+\.[0-9]+)"),
        ("docs/PRODUCT_SPEC.md", r"([0-9]+\.[0-9]+\.[0-9]+)"),
        ("docs/USER_GUIDE.md", r"Guide Version ([0-9.]+)"),
        ("dist/release_body.md", r"^## DirectPipe v([0-9.]+)")):
    match = re.search(expression, (root / name).read_text(encoding="utf-8"), re.M)
    if not match or match.group(1) != version:
        errors.append(f"Current document version mismatch: {name}")
guide = (root / "docs/STREAMDECK_GUIDE.md").read_text(encoding="utf-8")
if not re.search(re.escape(version + ".0"), guide):
    errors.append("Stream Deck guide version mismatch")

paths = subprocess.check_output(["git", "ls-files", "--cached", "--others", "--exclude-standard"], cwd=root, text=True).splitlines()
historical_names = {"MULTI_RECEIVER_4_4_0.md", "MONO_VST_ROUTING.md", "RECEIVER_RELIABILITY_UPDATE.md"}
release_record = root / f"docs/RELEASE_{version.replace('.', '_')}.md"
published = bool(re.search(r"^Status: Published\b", release_record.read_text(encoding="utf-8"), re.M))
# Once published, current guides must not keep the pre-release version label.
# Restrict this to version-qualified labels: test candidates and historical
# checkpoint prose remain valid in current documents.
stale_label = re.compile(
    rf"\b(?:v|Version\s+)?{re.escape(version)}(?:--dev\b|\s+\(?(?:candidate\b|후보|unreleased\b|"
    rf"in development\b|development build\b|개발 (?:중|빌드|버전)))"
    rf"|(?:Development version / 개발 버전|개발 버전)\s+{re.escape(version)}\b", re.I)
inventory = []
for rel in sorted(set(paths)):
    path = root / rel
    if not path.is_file() or path.suffix != ".md":
        continue
    historical = ((rel.startswith("dist/") and rel not in {"dist/release_body.md", f"dist/release_body_v{version}.md", "dist/RELEASE_NOTES.md"})
                  or "/superpowers/" in rel or path.name in historical_names
                  or (path.name.startswith(("RELEASE_", "DOCUMENTATION_AUDIT_", "PRE_RELEASE_REVIEW_")) and version.replace(".", "_") not in path.name))
    content = path.read_text(encoding="utf-8")
    inventory.append({"path": rel, "role": "historical" if historical else "current",
                      "sha256": hashlib.sha256(path.read_bytes()).hexdigest(), "lines": len(content.splitlines())})
    if historical:
        continue
    # Fenced examples are examples, not local navigational links.
    prose = re.sub(r"```.*?```", "", content, flags=re.S)
    if published and rel not in {f"docs/RELEASE_{version.replace('.', '_')}.md", f"docs/DOCUMENTATION_AUDIT_{version.replace('.', '_')}.md"}:
        for line in prose.splitlines():
            if stale_label.search(line):
                errors.append(f"Published version still labelled pre-release: {rel}: {line.strip()}")
    for target in re.findall(r"\]\(([^)]+)\)", prose):
        target = target.strip().split(' "')[0].strip("<>")
        if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*:", target) or target.startswith(("#", "/", "//")):
            continue
        target = target.split("#")[0]
        if not target or any(mark in target for mark in ("{", "}", "*", "$", "<", ">")):
            continue
        if not (path.parent / target).exists():
            errors.append(f"Missing local link: {rel}: {target}")

obsolete = ("Noise Removal requires 48", "Noise Removal은 48kHz 전용", "RNN state starts uninitialized", "ONLY safe approach")
source_inventory = []
for base in ("host/Source", "core", "plugins/receiver"):
    for path in sorted((root / base).rglob("*")):
        if path.suffix not in {".h", ".cpp"} or not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        source_inventory.append({"path": path.relative_to(root).as_posix(), "lines": len(text.splitlines()),
                                 "sha256": hashlib.sha256(path.read_bytes()).hexdigest()})
        for phrase in obsolete:
            if phrase in text:
                errors.append(f"Obsolete source claim: {path.relative_to(root)}: {phrase}")
# Current meter prose must not revive the post-Mono input-bar interpretation.
for name in ("docs/USER_GUIDE.md", "docs/PRODUCT_SPEC.md", "docs/NOISE_LR_METERS.md"):
    content = (root / name).read_text(encoding="utf-8")
    for phrase in ("post mapping/gain/mute", "after channel mapping", "Mono duplication displays equal channels"):
        if phrase in content:
            errors.append(f"Obsolete input-meter semantics: {name}: {phrase}")
for name in ("README.md", "docs/USER_GUIDE.md", "docs/PRODUCT_SPEC.md", "docs/AUTO_DESIGN.md",
             "docs/ARCHITECTURE.md", "docs/BUILDING.md", "dist/release_body.md"):
    current = (root / name).read_text(encoding="utf-8")
    for effect in ("DPWIM", "LiveTrack RNNoise"):
        if effect not in current:
            errors.append(f"Missing bundled effect coverage for {effect}: {name}")
    if "Install DPWIM" in current or "Update DPWIM" in current:
        errors.append(f"Obsolete DPWIM installation action: {name}")

# Both Auto paths must use the same selection, including on unsupported macOS builds.
chain = (root / "host/Source/Audio/VSTChain.cpp").read_text(encoding="utf-8")
selector = chain.partition("PluginSlot::Type autoDenoiser()")[2].partition("\n}")[0]
if "return PluginSlot::Type::AutoLiveTrackRNNoise;" not in selector or "bundled::" in selector:
    errors.append("Auto requires the native LiveTrack processor independently of the VST3 cache")
for method in ("replaceWithAutoProcessors", "addAutoProcessors"):
    auto = chain.partition(f"ActionResult VSTChain::{method}()")[2].partition("\n}")[0]
    if "autoDenoiser()" not in auto or "BuiltinDpwim" in auto:
        errors.append(f"Unexpected Auto noise processor selection in {method}")
# Changing always-on-top after attaching a native X11 child discards the editor.
editor = chain.partition("void VSTChain::openPluginEditor(")[2].partition("void VSTChain::closePluginEditor(")[0]
if not 0 <= editor.find("window->setAlwaysOnTop(") < editor.find("window->setContentOwned("):
    errors.append("Set the native window flags before attaching VST3 editors")
for name, required in (
        ("host/Source/Audio/VSTChain.cpp", ("builtin_dpwim", "builtin_livetrack_rnnoise", "bundled::resolve(")),
        ("host/Source/UI/PluginChainEditor.cpp", ("LiveTrack RNNoise", "DPWIM (Windows Input Mixer)")),
        ("host/CMakeLists.txt", ("BundledVst3.cpp", "LegacyDpwim.cpp")),
        ("tools/cmake/BundledVst3.cmake", ("DPWIM-v0.3.5-Windows-x64-VST3.zip",
            "LiveTrackRNNoise-v1.0.0-windows.zip", "LiveTrackRNNoise-v1.0.0-macos.zip",
            "directpipe_build_livetrack_linux", "EXPECTED_HASH")),
        ("tools/cmake/LiveTrackAuto.cmake", ("EXPECTED_HASH", "PluginEditor.cpp", "PluginProcessor.cpp", "dp_v1_rnn")),
        ("tools/cmake/LiveTrackLinux.cmake", ("LiveTrackRNNoise_VST3", "directpipe_extract_source"))):
    content = (root / name).read_text(encoding="utf-8")
    if any(item not in content for item in required):
        errors.append(f"Incomplete bundled effect integration: {name}")
    if any(item in content for item in ("DpwimInstaller", "Install DPWIM", "Update DPWIM", "EmbedLiveTrackRNNoise")):
        errors.append(f"Obsolete installer or port in bundled effect integration: {name}")
report = {"version": version, "documents": inventory, "source_files": source_inventory, "errors": errors,
          "limit": "Inventory/link/pattern checks supplement manual semantic review; no full correctness proof."}
if len(sys.argv) > 1:
    output = root / sys.argv[1]
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
print(f"Version {version}; {len(inventory)} documents ({sum(r['role']=='current' for r in inventory)} current); {len(source_inventory)} source files")
for error in errors:
    print(error)
raise SystemExit(bool(errors))
