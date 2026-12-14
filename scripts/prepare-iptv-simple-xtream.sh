#!/usr/bin/env bash
set -euo pipefail

ROOT="$GITHUB_WORKSPACE/pvr.xtreamcodes"
git clone --branch Omega --single-branch https://github.com/kodi-pvr/pvr.iptvsimple.git "$ROOT"

# Port the upstream Xtream Codes implementation onto Kodi 21/Omega.
# Preserve Omega's add-on version and changelog while applying the Xtream code.
OMEGA_VERSION="$(python3 - "$ROOT/pvr.iptvsimple/addon.xml.in" <<'PYVER'
from pathlib import Path
import re, sys
text = Path(sys.argv[1]).read_text()
match = re.search(r'<addon\\b[^>]*\\bversion="([^"]+)"', text)
if not match:
    raise SystemExit("Could not read the Kodi Omega add-on version")
print(match.group(1))
PYVER
)"
cp "$ROOT/pvr.iptvsimple/changelog.txt" "$RUNNER_TEMP/omega-changelog.txt"
git -C "$ROOT" config user.name "Kodi PVR Build"
git -C "$ROOT" config user.email "build@users.noreply.github.com"
git -C "$ROOT" fetch --no-tags origin 8d34d40c7cf5a01b7ee88df01c3bb6ac2c0ec0c7
if ! git -C "$ROOT" cherry-pick 8d34d40c7cf5a01b7ee88df01c3bb6ac2c0ec0c7; then
  # The upstream commit also bumps its add-on version/changelog. Resolve only
  # those metadata conflicts in favor of the feature patch; restore Omega
  # version and changelog immediately afterwards.
  git -C "$ROOT" checkout --theirs -- pvr.iptvsimple/addon.xml.in pvr.iptvsimple/changelog.txt
  git -C "$ROOT" add pvr.iptvsimple/addon.xml.in pvr.iptvsimple/changelog.txt
  git -C "$ROOT" -c core.editor=true cherry-pick --continue
fi
cp "$RUNNER_TEMP/omega-changelog.txt" "$ROOT/pvr.iptvsimple/changelog.txt"
python3 - "$ROOT/pvr.iptvsimple/addon.xml.in" "$OMEGA_VERSION" <<'PYVER'
from pathlib import Path
import re, sys
p = Path(sys.argv[1])
s = p.read_text()
s = re.sub(r'(version=")[^"]+(")', lambda m: m.group(1) + sys.argv[2] + m.group(2), s, count=1)
p.write_text(s)
PYVER

mv "$ROOT/pvr.iptvsimple" "$ROOT/pvr.xtreamcodes"

python3 - "$ROOT" <<'PY'
from pathlib import Path
import xml.etree.ElementTree as ET
import sys

root = Path(sys.argv[1])
cmake = root / "CMakeLists.txt"
s = cmake.read_text()
s = s.replace("project(pvr.iptvsimple)", "project(pvr.xtreamcodes)")
s = s.replace("addon_version(pvr.iptvsimple IPTV)", "addon_version(pvr.xtreamcodes IPTV)")
s = s.replace("build_addon(pvr.iptvsimple IPTV DEPLIBS)", "build_addon(pvr.xtreamcodes IPTV DEPLIBS)")
cmake.write_text(s)

addon = root / "pvr.xtreamcodes" / "addon.xml.in"
s = addon.read_text()
s = s.replace('id="pvr.iptvsimple"', 'id="pvr.xtreamcodes"')
s = s.replace('name="IPTV Simple Client"', 'name="Xtream Codes PVR Client"')
s = s.replace("https://github.com/kodi-pvr/pvr.iptvsimple", "https://github.com/oresio/pvr_xtream")
addon.write_text(s)

# Xtream login is the only user-facing source. Keep the existing in-memory
# M3U adapter internally; no external M3U/XMLTV file is requested.
settings = root / "pvr.xtreamcodes" / "resources" / "instance-settings.xml"
tree = ET.parse(settings)
doc = tree.getroot()
for element in list(doc.iter("setting")):
    sid = element.get("id", "")
    if sid in {"m3uPath", "m3uUrl", "m3uCache"}:
        parent = next((p for p in doc.iter() if element in list(p)), None)
        if parent is not None:
            parent.remove(element)
    elif sid == "m3uPathType":
        constraints = element.find("constraints")
        if constraints is not None:
            options = constraints.find("options")
            if options is not None:
                for option in list(options):
                    if (option.text or "").strip() != "2":
                        options.remove(option)
        default = element.find("default")
        if default is not None:
            default.text = "2"
    elif sid.startswith("xtream"):
        element.attrib.pop("parent", None)
        deps = element.find("dependencies")
        if deps is not None:
            element.remove(deps)
tree.write(settings, encoding="utf-8", xml_declaration=True)

for path in (root / "src").rglob("*"):
    if path.is_file() and path.suffix in {".h", ".cpp"}:
        text = path.read_text()
        text = text.replace("pvr.iptvsimple", "pvr.xtreamcodes")
        path.write_text(text)
PY
