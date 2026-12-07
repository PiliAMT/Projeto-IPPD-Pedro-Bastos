#!/bin/bash
# Testa se as versões original, sequencial e paralela produzem a MESMA saída.
set -e
mkdir -p saidas

echo "== Exemplo do enunciado (esperado: 9 81 82 36 42 92 104 157 196)"
./bin/bbs_par < inputs/exemplo.in 2>/dev/null

echo "== Comparando original x sequencial x paralela (entrada media)"
./bin/bbs_original < inputs/medio.in > saidas/original.txt
./bin/bbs_seq      < inputs/medio.in > saidas/seq.txt 2>/dev/null
cmp saidas/original.txt saidas/seq.txt && echo "original == sequencial: OK"

for t in 1 2 3 4 8 14; do
    OMP_NUM_THREADS=$t ./bin/bbs_par < inputs/medio.in > saidas/par.txt 2>/dev/null
    cmp saidas/seq.txt saidas/par.txt && echo "paralela com $t threads == sequencial: OK"
done
