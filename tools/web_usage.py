"""Match a local Chrome Status daily counter snapshot to the static inventory.
Read csspopularity.json and featurepopularity.json from the given folder.
No site access or browser execution. Regenerate web_inventory.csv afterwards.
"""
import argparse
import csv
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--date', default='2026-12-18')
    args = parser.parse_args()
    with (HERE / 'web_inventory.csv').open(encoding='utf8') as source:
        lookup = {r['feature'].lower(): r['feature'] for r in csv.DictReader(source)}
    usage = {}
    for dataset in ('css', 'feature'):
        path = args.folder / (dataset + 'popularity.json')
        for row in json.loads(path.read_bytes()):
            if row['date'] != args.date:
                continue
            key = row['property_name']
            if dataset == 'css':
                path_id = 'css.properties.' + key
            else:
                m = re.fullmatch(r'V8(\w+?)_(\w+)_(Method|AttributeGetter|AttributeSetter)', key)
                if not m:
                    continue
                path_id = 'api.' + m[1] + '.' + m[2]
            feature = lookup.get(path_id.lower())
            if not feature:
                continue
            pct = float(row['day_percentage']) * 100
            if feature not in usage or usage[feature][0] < pct:
                usage[feature] = (pct, row['date'], key, dataset)
    if not usage:
        parser.error('No matching counters for that date')
    with (HERE / 'web_usage.csv').open('w', newline='', encoding='utf8') as out:
        writer = csv.writer(out, lineterminator='\n')
        writer.writerow(['feature', 'percent', 'date', 'counter', 'dataset'])
        for key, (pct, date, name, dataset) in sorted(usage.items(), key=lambda x: -x[1][0]):
            writer.writerow([key, format(pct, '.8g'), date, name, dataset])


if __name__ == '__main__':
    main()
