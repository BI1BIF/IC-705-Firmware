"""Build the browser's offline country, province and city catalog from GeoNames."""

import csv
import gzip
from io import TextIOWrapper
import json
from pathlib import Path
import re
import sys
from zipfile import ZipFile


def rows(path):
    with path.open(encoding="utf-8") as stream:
        yield from csv.reader((line for line in stream if not line.startswith("#")), delimiter="\t")


def chinese(aliases):
    return next((name for name in aliases.split(",") if re.fullmatch(r"[\u3400-\u9fff]{2,16}", name)), "")


source = Path(sys.argv[1])
out = Path(__file__).resolve().parents[1] / "docs/map-browser/places.json.gz"
countries = {row[0]: [row[4], {}, []] for row in rows(source / "countryInfo.txt") if len(row) > 4}
for code, name, *_ in rows(source / "admin1CodesASCII.txt"):
    country, subdivision = code.split(".", 1)
    if country in countries:
        countries[country][1][subdivision] = name

with ZipFile(source / "cities1000.zip") as archive, archive.open("cities1000.txt") as raw:
    for data in csv.reader(TextIOWrapper(raw, encoding="utf-8"), delimiter="\t"):
        place_id, name, ascii_name, aliases, lat, lon, _, kind, country, _, admin, *_ = data
        if country not in countries or kind in {"PPLQ", "PPLH", "PPLW"}:
            continue
        cn = chinese(aliases)
        # Province codes remain useful even for countries without a named first-level division.
        countries[country][2].append([
            int(place_id), name, ascii_name if ascii_name != name else "", cn if cn != name else "",
            admin, round(float(lon), 5), round(float(lat), 5), int(data[14]), kind,
        ])

for _, _, cities in countries.values():
    cities.sort(key=lambda row: (-row[7], row[1]))
with out.open("wb") as stream, gzip.GzipFile(fileobj=stream, mode="wb", mtime=0) as packed:
    packed.write(json.dumps(countries, ensure_ascii=False, separators=(",", ":")).encode("utf-8"))
print(f"{len(countries)} countries and territories, {sum(len(data[2]) for data in countries.values())} places, {out.stat().st_size:,} bytes")
