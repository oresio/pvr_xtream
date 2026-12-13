#!/usr/bin/env bash
set -euo pipefail

ROOT="$GITHUB_WORKSPACE/pvr.xtreamcodes"
git clone https://github.com/kodi-pvr/pvr.iptvsimple.git "$ROOT"
git -C "$ROOT" checkout 50f9fbcc7facbee49dcd6d5c0f487ca6e8ffb1a4

# Keep the upstream PVR implementation, including its Xtream API backend,
# channel/group/EPG caches, connection manager and Kodi PVR lifecycle.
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

# Make the existing Xtream path the only selectable source. The upstream
# loader still uses its in-memory M3U adapter internally to reuse its mature
# parser; no M3U file or URL is exposed to the user.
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
        element.set("label", "30081")
        element.set("help", "-1")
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

# The upstream code stores caches and provider data under this add-on ID.
for path in (root / "src").rglob("*"):
    if path.is_file() and path.suffix in {".h", ".cpp"}:
        text = path.read_text()
        text = text.replace("pvr.iptvsimple", "pvr.xtreamcodes")
        path.write_text(text)
PY
