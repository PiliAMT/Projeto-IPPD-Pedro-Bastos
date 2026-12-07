# Paralelização do gerador Blum Blum Shub com OpenMP

Trabalho final de Introdução ao Processamento Paralelo e Distribuído.

**Problema escolhido:** Problema B, *Blum Blum Shub Random Number Generator*, da
8ª Maratona de Programação Paralela (WSCAD-SSC/SBAC-PAD 2013):
<https://github.com/hpc-fci-mackenzie/mpp/blob/master/13/problemset.pdf>

## Estrutura do repositório

| Caminho | Conteúdo |
|---|---|
| `original/` | Código sequencial original da maratona (`bbs.cpp`), sem alterações, com a entrada de exemplo, o Makefile original e o enunciado |
| `src/bbs_seq.cpp` | Versão sequencial usada como base (mesmo algoritmo do original, saída mais rápida) |
| `src/bbs_par.cpp` | Versão paralela com OpenMP |
| `inputs/` | Entradas: `exemplo.in` (do enunciado), `medio.in` (1 milhão de números), `grande.in` (100 milhões) |
| `scripts/testa.sh` | Confere se todas as versões produzem exatamente a mesma saída |
| `scripts/bench.sh` | Executa as medições de tempo e gera `resultados/tempos.csv` |
| `scripts/graficos.py` | Gera `resultados/tabela.md` e `resultados/graficos.png` |
| `resultados/` | Tempos medidos, tabela e gráficos |

## Como compilar e executar

Requisitos: `g++` com C++17 e OpenMP, `make`, Python 3 com `matplotlib` (só para os gráficos).

```bash
make                    # compila bin/bbs_original, bin/bbs_seq e bin/bbs_par
make test               # verifica se as saídas são idênticas

# Executar (entrada pela stdin, números na stdout, tempo na stderr)
./bin/bbs_seq < inputs/exemplo.in
OMP_NUM_THREADS=4 ./bin/bbs_par < inputs/exemplo.in
# -> 9 81 82 36 42 92 104 157 196

# Entrada grande (a saída tem ~1,1 GB; para só ver o tempo, descarte a saída)
OMP_NUM_THREADS=14 ./bin/bbs_par < inputs/grande.in > /dev/null

# Medições + tabela + gráficos
./scripts/bench.sh          # padrão: inputs/grande.in, 10 execuções
python3 scripts/graficos.py
```

## 1. Descrição do problema

O Blum Blum Shub (BBS) é um gerador de números pseudoaleatórios. Partindo de uma
semente x₀ e de dois primos p e q, cada número é obtido a partir do anterior:

    x(i) = x(i-1)² mod M,   onde M = p·q

O programa recebe `<seed> <p> <q> <N>` e deve imprimir os N primeiros números da sequência.

## 2. Análise do código sequencial

O código original (`original/bbs.cpp`) faz:

1. um laço de N iterações, cada uma com uma multiplicação e um módulo (`x = x*x % M`),
   guardando o resultado num vetor;
2. a impressão de todos os números com `std::cout`.

**Onde está o custo:** todo o tempo está nesse laço de N iterações e na impressão
(a leitura da entrada é desprezível). Medições auxiliares com 1 thread e N = 10⁸ indicaram,
aproximadamente:

- conversão dos números para texto: cerca de metade do tempo;
- alocação e preenchimento da memória da saída (~1,1 GB): cerca de 1/4;
- o cálculo `x*x % M` em si: cerca de 1/4.

Ou seja, **gerar a saída custa mais que calcular os números**. Por isso a conversão para
texto também precisa ser paralelizada; senão ela vira a parte sequencial que limita o
speedup (Lei de Amdahl).

**A dependência:** cada x(i) depende de x(i-1). O laço **não pode** ser paralelizado
diretamente com `#pragma omp parallel for`, porque a iteração i precisa do resultado da i-1.

**Versão sequencial de referência (`src/bbs_seq.cpp`):** mantém exatamente o mesmo
algoritmo do original, com estas mudanças:
- escreve os números como texto num buffer e grava tudo de uma vez com `fwrite`
  (a mesma técnica da versão paralela, para a comparação ser justa). O original, com
  `cout`, levou ~6,8 s para N = 10⁸ numa medição isolada;
- exige `M < 2³²`, para que `x*x` caiba em 64 bits sem overflow;
- mede o próprio tempo e imprime na stderr;
- corrige o `delete a` do original (deveria ser `delete[]`), já que não usa mais o vetor.

## 3. Estratégia de paralelização

### Ideia central: o "salto"

O enunciado dá a fórmula que permite calcular **qualquer** x(k) direto a partir da
semente, sem passar pelos anteriores (Teorema de Euler):

    x(k) = x₀^( 2^k mod λ(M) ) mod M,   onde λ(M) = mmc(p-1, q-1)

O expoente 2^k seria gigantesco. Mas, como x₀^λ ≡ 1 (mod M), o expoente pode ser reduzido
mod λ. As duas potências são calculadas com **exponenciação modular rápida**
(`pot_mod`), que leva O(log k) passos: percorre os bits do expoente, eleva a base ao
quadrado a cada passo e multiplica no resultado quando o bit vale 1.

Condição: a fórmula só vale se mdc(x₀, M) = 1. O programa verifica isso.

> O código original já tinha uma função de salto (`operator()(size_t i)`), mas ela
> usa `pow()` de ponto flutuante: `pow(2, i)` estoura para i > ~60 e `pow(seed, e)` perde
> precisão. Por isso ela foi reescrita com `pot_mod`.

### Decomposição

Os N números são divididos em **blocos contíguos** (16 blocos por thread). Para cada bloco:

1. calcula o valor inicial com o salto (`pot_mod`);
2. gera os números do bloco com a recorrência normal `x = x*x % M`;
3. converte cada número para texto num **buffer próprio** do bloco.

Depois do laço paralelo, os buffers são escritos **na ordem dos blocos**, então a
saída é idêntica à sequencial.

```cpp
#pragma omp parallel for schedule(dynamic)
for (uint64_t b = 0; b < nblocos; b++) {
    uint64_t ini = n * b / nblocos;
    uint64_t fim = n * (b + 1) / nblocos;
    uint64_t x = pot_mod(seed, pot_mod(2, ini, lambda), M);   // salto
    ... gera x(ini+1) .. x(fim) e escreve no buffer do bloco ...
}
for (b = 0; b < nblocos; b++) fwrite(saida[b] ...);           // escrita em ordem
```

### Sincronização

Nenhuma durante o cálculo: os blocos são totalmente independentes, sem variáveis
compartilhadas que sejam alteradas (cada bloco escreve só no seu próprio buffer). A única
sincronização é a barreira implícita no fim do `parallel for`, antes da escrita.

### Balanceamento de carga

Os blocos têm o mesmo tamanho, mas a CPU de testes tem **núcleos de velocidades
diferentes** (ver Ambiente). Com uma divisão estática, as threads nos núcleos rápidos
ficariam esperando as dos lentos. Por isso foram usados **mais blocos que threads**
(16 por thread) com `schedule(dynamic)`: quem termina um bloco pega o próximo livre.

O custo extra de ter mais blocos é um salto por bloco: cerca de 120 multiplicações
modulares, desprezível perto dos ~450 mil números de cada bloco.

## 4. Ambiente de testes

| Item | Valor |
|---|---|
| CPU | Intel Core Ultra 5 235U (notebook) |
| Núcleos | 12 núcleos / 14 threads: 2 núcleos P com Hyper-Threading (até 4,9 GHz), 8 núcleos E (até 4,2 GHz), 2 núcleos E de baixo consumo (até 2,4 GHz) |
| Cache | L2 10 MiB, L3 12 MiB |
| Memória | 14 GiB |
| Sistema | Ubuntu 24.04.5 LTS, kernel 7.0.0-44-generic |
| Compilador | g++ 13.3.0 |
| Flags | `-O3 -std=c++17 -Wall` (+ `-fopenmp` na versão paralela) |

## 5. Metodologia

- **Entrada:** `inputs/grande.in` = `3 65519 65479 100000000`. São 10⁸ números, com p e q primos
  (≡ 3 mod 4, como recomendado para o BBS) e M = 4.290.118.601 < 2³².
- **Configurações:** versão sequencial e versão paralela com 1, 2, 4, 8 e 14 threads
  (`OMP_NUM_THREADS`).
- **Repetições:** 10 execuções de cada configuração, intercaladas. São apresentados a média
  e o desvio padrão amostral.
- **O que é medido:** o tempo dentro do programa, de depois da leitura da entrada até a
  escrita da saída (inclui cálculo, conversão para texto, alocação e escrita). A saída é
  descartada em `/dev/null` para não medir o disco.
- **Aquecimento:** antes de **cada** medição o programa é executado uma vez e o resultado
  é descartado (ver seção 7, "Turbo e temperatura").
- **Corretude:** `make test` compara byte a byte a saída do original, da sequencial e da
  paralela com 1, 2, 3, 4, 8 e 14 threads.
- **Speedup e eficiência:** Speedup(p) = T(1 thread) / T(p threads) e
  Eficiência(p) = Speedup(p) / p. A referência é a **versão paralela com 1 thread**, que
  executa exatamente o mesmo código. A versão sequencial ficou ~40% mais lenta que ela,
  pelo motivo explicado na seção 7.

## 6. Resultados

Média de 10 execuções por configuração, N = 10⁸.

| Versão | Threads | Tempo médio (s) | Desvio padrão (s) | Speedup | Eficiência |
|---|---:|---:|---:|---:|---:|
| Sequencial | 1 | 1.967 | 0.126 | – | – |
| Paralela | 1 | 1.389 | 0.052 | 1.00 | 100% |
| Paralela | 2 | 0.756 | 0.028 | 1.84 | 92% |
| Paralela | 4 | 0.464 | 0.028 | 3.00 | 75% |
| Paralela | 8 | 0.292 | 0.016 | 4.75 | 59% |
| Paralela | 14 | 0.239 | 0.020 | 5.80 | 41% |

Em relação à versão sequencial, o ganho com 14 threads é de **8,2×** (1,967 s → 0,239 s).

![Tempo, speedup e eficiência](resultados/graficos.png)

Dados brutos: [`resultados/tempos.csv`](resultados/tempos.csv).

## 7. Discussão e limitações

### Lei de Amdahl

Se uma fração f do programa não escala, o speedup máximo com p threads é
S(p) = 1 / (f + (1 − f)/p). Com **f ≈ 10%**, a lei reproduz bem os resultados:

| Threads | Speedup medido | Amdahl com f = 0,10 |
|---:|---:|---:|
| 2 | 1,84 | 1,82 |
| 4 | 3,00 | 3,08 |
| 8 | 4,75 | 4,71 |
| 14 | 5,80 | 6,09 |

Com f = 10%, o limite teórico (infinitas threads) seria 10×.

### De onde vêm os ~10% que não escalam

1. **Memória da saída.** O programa aloca e preenche ~1,1 GB. Na primeira escrita em cada
   página de memória, o sistema operacional precisa mapeá-la (*page fault*), e esse
   trabalho do kernel escala mal quando várias threads fazem isso ao mesmo tempo. Num
   teste só de alocação, 14 threads foram apenas ~4× mais rápidas que 1.
2. **Partes sequenciais:** leitura da entrada e escrita final dos buffers em ordem
   (pequenas, pois a saída vai para `/dev/null`).
3. **Núcleos diferentes.** 14 threads não equivalem a 14 núcleos iguais: 4 das threads são
   pares de Hyper-Threading que dividem os 2 núcleos P, 8 rodam em núcleos E (mais lentos)
   e 2 em núcleos E de baixo consumo (até 2,4 GHz). Isso explica boa parte da queda de
   eficiência de 8 para 14 threads.
4. **Frequência e temperatura.** Com mais núcleos ativos o notebook esquenta mais e reduz
   a frequência de todos eles.

### Turbo e temperatura (problema de medição encontrado)

Nas primeiras medições (sem aquecimento), apareceram **eficiência acima de 100%** e
desvio padrão muito alto. Monitorando a CPU, vimos que a frequência cai de 4,9 GHz para
~1,9 GHz em menos de 1 segundo de uso, com a CPU a ~80 °C. As execuções curtas
(paralelas, ~0,3 s) terminavam ainda em turbo, enquanto as longas (sequencial, ~2 s)
rodavam quase todo o tempo em frequência reduzida, o que inflava o speedup.

O ideal seria desligar o turbo, mas isso exige acesso de administrador, indisponível na
máquina de testes. A solução foi **executar o programa uma vez antes de cada medição**
(aquecimento), para todas as medições começarem com a CPU no mesmo estado. Com isso, o
desvio padrão ficou abaixo de 10% da média e a eficiência voltou a ficar ≤ 100%.

### False sharing (problema de desempenho encontrado)

Na primeira versão, cada bloco fazia `saida[b].append(...)` direto no vetor de strings. Com
2 threads ficava **mais lento** que com 1 (~3,0 s contra ~2,2 s). O motivo: cada `append`
atualiza o tamanho guardado dentro do objeto `std::string`, e objetos vizinhos do vetor
ficam na mesma linha de cache. Threads diferentes escrevendo em blocos vizinhos ficavam
disputando essa linha (*false sharing*). A correção foi montar o texto num buffer local e
só no final movê-lo para `saida[b]`. Com 14 threads, o tempo caiu de ~1,1 s para ~0,4 s
(medições preliminares, ainda sem aquecimento).

### Sequencial mais lenta que a paralela com 1 thread

As duas fazem o mesmo trabalho, mas a sequencial levou ~1,97 s contra ~1,39 s. Medindo as
fases separadamente, a alocação custa igual nas duas (~0,3 s) e a diferença está toda no
laço principal. Isso indica diferença no código de máquina gerado pelo compilador (na
versão OpenMP o laço fica numa função separada criada pelo compilador, com variáveis
locais, o que facilita a otimização). Não aprofundamos a investigação (as ferramentas de
profiling estavam bloqueadas na máquina de testes). Para não inflar o speedup, a
referência usada foi a versão paralela com 1 thread.

### Outras limitações

- `p·q` precisa ser menor que 2³² (para `x*x` caber em 64 bits) e a semente precisa ser
  prima com `p·q`.
- Toda a saída fica em memória antes de ser escrita (~11 bytes por número). Para N muito
  maior que 10⁸, seria preciso processar em lotes.
- Os resultados valem para essa máquina (notebook com núcleos heterogêneos e limitação
  térmica); num servidor com núcleos iguais e refrigeração melhor a eficiência tende a ser maior.

## 8. Divisão do trabalho

Trabalho individual.

- **Pedro Luiz Menezes Magalhães Bastos:** escolha do problema, definição dos requisitos e da abordagem,
  acompanhamento das decisões e dos testes, revisão do código e do relatório e apresentação.
- **Claude (LLM):** implementação do código, scripts e rascunho do relatório, sob
  orientação (ver seção 9).

## 9. Uso de LLM

Usei o Claude Opus 5.5 (Anthropic), pelo Claude Code no VS Code, como assistente ao longo
do trabalho.
A partir disso fui conduzindo as
etapas em conversa com a ferramenta: análise do enunciado e do código original, versões
sequencial e paralela, Makefile, scripts de teste e de medição, e o rascunho deste relatório.

A corretude foi conferida com `make test` e todos os números do relatório vêm das medições
salvas em `resultados/tempos.csv`.
