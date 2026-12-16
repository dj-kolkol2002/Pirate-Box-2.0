#!/usr/bin/env python3
"""Audit authored C++ UI literals against the English resource catalog.

Does not read runtime configuration, alter the locale, or execute a backend.
"""
import ast
from collections import Counter
import json
from pathlib import Path
import re
import sys
import warnings

warnings.filterwarnings("ignore", category=SyntaxWarning)
ROOT = Path(__file__).resolve().parent.parent
TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|\'(?:\\.|[^\'\\])*\'|"(?:\\.|[^"\\])*"', re.S)


def sources():
    return [ROOT / "main.cpp", *ROOT.glob("*-ui.h"),
            *ROOT.glob("ui/*.h"), *ROOT.glob("ui/*.cpp")]


def literals(source):
    parts = list(TOKEN.finditer(source))
    i = 0
    while i < len(parts):
        first = parts[i]
        if not first.group().startswith('"'):
            i += 1
            continue
        last = first
        value = ast.literal_eval(first.group())
        j = i + 1
        while j < len(parts) and parts[j].group().startswith('"') and not source[last.end():parts[j].start()].strip():
            value += ast.literal_eval(parts[j].group())
            last = parts[j]
            j += 1
        yield first.start(), last.end(), value
        i = j


def wrapped(source, start):
    prefix = source[max(0, start - 150):start]
    return bool(re.search(r'(?:PirateUi::text|(?:\b|::)tr|pirateTranslate|\bt|QCoreApplication::translate)\s*\(\s*(?:QStringLiteral\s*\(\s*)?$', prefix))


def main():
    catalog = json.loads((ROOT / "resources/i18n/en.json").read_text())
    problems = []
    for source, translation in catalog.items():
        if not translation:
            problems.append(f"Empty translation: {source}")
        if Counter(re.findall(r"%L?\d+|%n", source)) != Counter(re.findall(r"%L?\d+|%n", translation)):
            problems.append(f"Placeholder mismatch: {source}")
        if source.count("\n") != translation.count("\n"):
            problems.append(f"Newline mismatch: {source}")
    coverage = 0
    for path in sources():
        # Catalog loader itself has no authored UI.
        if path.name == "i18n.h":
            continue
        source = path.read_text()
        for start, _, value in literals(source):
            if value in catalog and catalog[value] != value:
                coverage += 1
                if not wrapped(source, start):
                    problems.append(f"{path.relative_to(ROOT)}:{source[:start].count(chr(10)) + 1}: unwrapped UI: {value!r}")
            elif (re.search("[ąćęłńóśźżĄĆĘŁŃÓŚŹŻ]", value) or re.search(
                    r"\b(?:Brak|Nie|Anuluj|Aktualnie|Zapisz|Kopiuj|Zastosuj|Zamontuj|"
                    r"Wybierz|Pobieranie|Wysylanie|Tak|Wycisz|Gotowe|Gotowy|Nieznany|"
                    r"Aktywny|Nieaktywny|Nazwa|Parametr|Technologia|Parowanie|Zaufanie)\b",
                    value)) and value not in catalog:
                # Constants such as prebuilt report decoration may still need a
                # catalog entry even when they are not labels.
                problems.append(f"{path.relative_to(ROOT)}:{source[:start].count(chr(10)) + 1}: uncatalogued Polish literal: {value!r}")
    for problem in problems:
        print(problem, file=sys.stderr)
    print(f"English catalog: {len(catalog)} entries; {coverage} UI literals checked; {len(problems)} problems.")
    return int(bool(problems))


if __name__ == "__main__":
    raise SystemExit(main())
