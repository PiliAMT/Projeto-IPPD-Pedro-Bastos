#!/usr/bin/env python3
"""Lê resultados/tempos.csv e gera:
   - resultados/tabela.md   (tabela em Markdown para colar no README)
   - resultados/graficos.png (tempo, speedup e eficiência)

Speedup(p)    = tempo médio com 1 thread / tempo médio com p threads
                (referência = versão paralela com 1 thread, que executa exatamente
                 o mesmo código; ver README)
Eficiência(p) = Speedup(p) / p
"""
import csv
import statistics
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

# Lê os tempos agrupados por (versao, threads)
tempos = {}
with open("resultados/tempos.csv") as f:
    for linha in csv.DictReader(f):
        chave = (linha["versao"], int(linha["threads"]))
        tempos.setdefault(chave, []).append(float(linha["tempo"]))

seq = tempos[("seq", 1)]
t_seq = statistics.mean(seq)
threads = sorted(t for (v, t) in tempos if v == "par")

media = [statistics.mean(tempos[("par", p)]) for p in threads]
desvio = [statistics.stdev(tempos[("par", p)]) for p in threads]
t_1 = media[0]  # versão paralela com 1 thread
speedup = [t_1 / m for m in media]
eficiencia = [s / p for s, p in zip(speedup, threads)]

# ---- Tabela em Markdown ----
n = len(seq)
linhas = [
    f"Média de {n} execuções por configuração.",
    "",
    "| Versão | Threads | Tempo médio (s) | Desvio padrão (s) | Speedup | Eficiência |",
    "|---|---:|---:|---:|---:|---:|",
    f"| Sequencial | 1 | {t_seq:.3f} | {statistics.stdev(seq):.3f} | – | – |",
]
for p, m, d, s, e in zip(threads, media, desvio, speedup, eficiencia):
    linhas.append(f"| Paralela | {p} | {m:.3f} | {d:.3f} | {s:.2f} | {e * 100:.0f}% |")
open("resultados/tabela.md", "w").write("\n".join(linhas) + "\n")
print("\n".join(linhas))

# ---- Gráficos ----
AZUL, CINZA, TEXTO = "#257de0", "#999999", "#191919"
plt.rcParams.update({"font.size": 11, "axes.edgecolor": CINZA, "axes.labelcolor": TEXTO,
                     "xtick.color": TEXTO, "ytick.color": TEXTO,
                     "axes.spines.top": False, "axes.spines.right": False})
fig, (ax1, ax2, ax3) = plt.subplots(1, 3, figsize=(15, 4.5))

ax1.errorbar(threads, media, yerr=desvio, color=AZUL, lw=2, marker="o", ms=8, capsize=4)
ax1.set_title("Tempo de execução (média ± desvio)")
ax1.set_ylabel("Tempo (s)")
ax1.set_ylim(bottom=0)

ax2.plot(threads, threads, color=CINZA, lw=1.5, ls="--")
ax2.text(threads[-1], threads[-1], " ideal", color=CINZA, va="center")
ax2.plot(threads, speedup, color=AZUL, lw=2, marker="o", ms=8)
ax2.set_title("Speedup")
ax2.set_ylabel("Speedup (× 1 thread)")

ax3.plot(threads, [e * 100 for e in eficiencia], color=AZUL, lw=2, marker="o", ms=8)
ax3.set_title("Eficiência")
ax3.set_ylabel("Eficiência (%)")
ax3.set_ylim(0, max(110, max(eficiencia) * 110))

for ax in (ax1, ax2, ax3):
    ax.set_xlabel("Número de threads")
    ax.set_xticks(threads)
    ax.grid(True, color="#e5e5e5", lw=0.8)
    ax.set_axisbelow(True)

fig.tight_layout()
fig.savefig("resultados/graficos.png", dpi=150)
print("Gráficos salvos em resultados/graficos.png")
