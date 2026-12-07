#!/bin/bash
# Roda a versão sequencial e a paralela várias vezes e salva os tempos em CSV.
# Uso: ./scripts/bench.sh [entrada] [repeticoes]
# Saída: resultados/tempos.csv  (colunas: versao,threads,execucao,tempo)
set -e
ENTRADA=${1:-inputs/grande.in}
REPS=${2:-10}
THREADS="1 2 4 8 14"
CSV=resultados/tempos.csv

make -s
mkdir -p resultados
echo "versao,threads,execucao,tempo" > $CSV

# Aquecimento: roda o programa uma vez (resultado descartado) antes de CADA medição.
# O notebook reduz a frequência da CPU quando esquenta (turbo). Aquecendo antes,
# todas as medições começam com a CPU no mesmo estado, e a comparação fica justa.
aquece() { OMP_NUM_THREADS=14 ./bin/bbs_par < "$ENTRADA" > /dev/null 2>&1; }

# Extrai o número da linha "tempo: X s" que o programa escreve no stderr.
# A saída (os números) vai para /dev/null: medimos o cálculo, não o disco.
tempo() { "$@" < "$ENTRADA" 2>&1 >/dev/null | awk '/tempo:/ {print $2}'; }

for r in $(seq 1 $REPS); do
    aquece
    echo "seq,1,$r,$(tempo ./bin/bbs_seq)" >> $CSV
    for t in $THREADS; do
        aquece
        echo "par,$t,$r,$(OMP_NUM_THREADS=$t tempo ./bin/bbs_par)" >> $CSV
    done
    echo "execução $r/$REPS concluída"
done

echo "Tempos salvos em $CSV"
