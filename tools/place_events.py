"""Writes the event places found by mm_eventsites into assets/events/<map>.json, one line per place, the rest of the file untouched."""
import json
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EVENTS = ROOT / "assets" / "events"
FEWEST_SITES = 2
SITES_BLOCK = re.compile(r'      "sites": \[\n.*?\n      \]', re.S)


def found_sites(tool, district):
    result = subprocess.run([str(tool), district], cwd=ROOT, capture_output=True, text=True, check=True)
    return district, json.loads(result.stdout)[district]


def with_sites(text, event_id, sites):
    start = text.index(f'"id": "{event_id}"')
    block = SITES_BLOCK.search(text, start)
    authored = [s for s in json.loads("{" + block.group(0) + "}")["sites"] if "fixtures" not in s]
    chosen = sites if len(sites) >= FEWEST_SITES else sites + authored
    if not chosen:
        return text
    lines = ",\n".join("        " + json.dumps(site) for site in chosen)
    return text[: block.start()] + '      "sites": [\n' + lines + "\n      ]" + text[block.end() :]


def main():
    tool = Path(sys.argv[1]).resolve()
    districts = sys.argv[2:] or sorted(path.stem for path in EVENTS.glob("*.json"))
    with ThreadPoolExecutor(4) as pool:
        for district, events in pool.map(lambda d: found_sites(tool, d), districts):
            path = EVENTS / f"{district}.json"
            text = path.read_bytes().decode("utf-8")
            unix = text.replace("\r\n", "\n")
            for event_id, sites in events.items():
                unix = with_sites(unix, event_id, sites)
            json.loads(unix)
            path.write_bytes((unix.replace("\n", "\r\n") if "\r\n" in text else unix).encode("utf-8"))
            print(district, sum(len(s) for s in events.values()), "Orte")


main()
