#!/usr/bin/env python3
"""Checks the translations: same keys everywhere, same placeholders, same number of choices."""
import pathlib
import re
import sys

LINE = re.compile(r'^\{"(.*)", "(.*)"\},$')
PLACEHOLDER = re.compile(r'%[ds]')
tables = {}
problems = 0


def problem(text):
    global problems
    problems += 1
    print(text)


for path in sorted(pathlib.Path(__file__).parent.glob('*.inc')):
    table = tables[path.stem] = {}
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        if not line or line.startswith('//'):
            continue
        match = LINE.match(line)
        if not match:
            problem(f'{path.name}:{number}: not a valid line')
            continue
        source, text = match.groups()
        if source in table:
            problem(f'{path.name}:{number}: "{source}" appears twice')
        table[source] = text
        if PLACEHOLDER.findall(source) != PLACEHOLDER.findall(text) or source.count('|') != text.count('|'):
            problem(f'{path.name}:{number}: placeholders or choices differ')

everything = set().union(*tables.values())
for name, table in tables.items():
    for source in sorted(everything - table.keys()):
        problem(f'{name}: missing "{source}"')
print(f'{len(tables)} languages, {len(everything)} texts, {problems} problems')
sys.exit(problems > 0)
