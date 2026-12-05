#!/usr/bin/env python3
"""Reporte dans port/src/soustitres.c les phrases relues dans la page de correction des voix du commentateur.

    python tools/soustitres.py voix_commentateur.json

voix_commentateur.json vient du bouton « Exporter » de la page (numéro du son -> phrase ; phrase vide : pas de
sous-titre pour ce son). Chaque ligne de la table PHRASES porte la clé du son, son numéro et la phrase ; seules les
phrases changent (les clés et les numéros restent). Puis recompiler (build.sh)."""
import json, os, re, sys

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'soustitres.c')
LIGNE = re.compile(r'(\{ 0x[0-9A-F]{8}, )(\d+)(, )"((?:[^"\\]|\\.)*)"( \},)')


def c_str(t):
    return t.replace('\\', '\\\\').replace('"', '\\"').replace('\n', ' ').strip()


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    J = {int(k): v for k, v in json.load(open(sys.argv[1], encoding='utf-8')).items()}
    s = open(SRC, encoding='utf-8').read()
    vus, chg = set(), 0
    def rep(m):
        nonlocal chg
        n = int(m.group(2)); vus.add(n)
        if n not in J: return m.group(0)
        t = c_str(J[n])
        if t != m.group(4): chg += 1
        return f'{m.group(1)}{n}{m.group(3)}"{t}"{m.group(5)}'
    s = LIGNE.sub(rep, s)
    open(SRC, 'w', encoding='utf-8', newline='').write(s)
    absents = sorted(set(J) - vus)
    print(f'{chg} ligne(s) changée(s)' + (f' ; numéros inconnus de la table : {absents}' if absents else ''))


if __name__ == '__main__':
    main()
