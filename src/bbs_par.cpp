// Blum Blum Shub - versão PARALELA (OpenMP)
//
// Problema: x(i) = x(i-1)^2 mod M depende do valor anterior, então o laço
// não pode ser paralelizado diretamente.
//
// Solução: pelo Teorema de Euler dá para calcular qualquer x(k) direto da semente:
//
//     x(k) = seed^( 2^k mod lambda ) mod M,   com lambda = mmc(p-1, q-1)
//
// Então dividimos os N números em blocos. Cada bloco:
//   1) calcula seu valor inicial com a fórmula acima ("salto");
//   2) gera o resto do bloco com a recorrência normal, num buffer de texto próprio.
// Os blocos são independentes (sem sincronização). No final, os buffers são
// escritos em ordem.
//
// Entrada (stdin):  <seed> <p> <q> <N>
// Saída   (stdout): os N números separados por espaço (idêntica à versão sequencial)

#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
#include <charconv>
#include <omp.h>

// Escreve x como texto na posição p, seguido de um espaço.
// Retorna a posição logo depois do que foi escrito.
static char* escreve_numero(char* p, uint64_t x)
{
    p = std::to_chars(p, p + 10, x).ptr;   // x < 2^32 tem no máximo 10 dígitos
    *p++ = ' ';
    return p;
}

// Máximo divisor comum (algoritmo de Euclides).
static uint64_t mdc(uint64_t a, uint64_t b)
{
    while (b != 0) {
        uint64_t r = a % b;
        a = b;
        b = r;
    }
    return a;
}

// Exponenciação modular rápida: calcula (base^exp) mod m em O(log exp) passos.
// Ideia: percorre os bits do expoente; a cada passo eleva a base ao quadrado
// e, quando o bit é 1, multiplica no resultado.
// Exige m < 2^32 para que os produtos caibam em 64 bits.
static uint64_t pot_mod(uint64_t base, uint64_t exp, uint64_t m)
{
    uint64_t resultado = 1 % m;
    base %= m;
    while (exp > 0) {
        if (exp & 1) resultado = (resultado * base) % m;
        base = (base * base) % m;
        exp >>= 1;
    }
    return resultado;
}

int main()
{
    uint64_t seed, p, q, n;
    if (scanf("%lu %lu %lu %lu", &seed, &p, &q, &n) != 4) {
        fprintf(stderr, "erro: entrada deve ser <seed> <p> <q> <N>\n");
        return 1;
    }

    double inicio = omp_get_wtime();

    uint64_t M = p * q;
    if (M >= (1ULL << 32) || seed >= M) {
        fprintf(stderr, "erro: exige p*q < 2^32 e seed < p*q\n");
        return 1;
    }
    // A fórmula de salto (Teorema de Euler) só vale se seed e M forem primos entre si.
    if (mdc(seed, M) != 1) {
        fprintf(stderr, "erro: seed deve ser primo com p*q\n");
        return 1;
    }
    uint64_t lambda = (p - 1) / mdc(p - 1, q - 1) * (q - 1);  // mmc(p-1, q-1)

    // Mais blocos que threads: as threads que terminam antes pegam novos blocos
    // (schedule dynamic). Importante em CPUs com núcleos de velocidades diferentes.
    uint64_t nblocos = (uint64_t)omp_get_max_threads() * 16;
    if (nblocos > n) nblocos = (n > 0) ? n : 1;

    std::vector<std::string> saida(nblocos);  // um buffer de texto por bloco

    #pragma omp parallel for schedule(dynamic)
    for (uint64_t b = 0; b < nblocos; b++) {
        uint64_t ini = n * b / nblocos;        // bloco b gera os números ini+1 .. fim
        uint64_t fim = n * (b + 1) / nblocos;

        // Salto: x(ini) = seed^(2^ini mod lambda) mod M
        uint64_t x = pot_mod(seed, pot_mod(2, ini, lambda), M);

        // Buffer LOCAL do bloco. Na primeira versão fazíamos saida[b].append(...)
        // a cada número: isso altera o tamanho guardado no objeto string, e objetos
        // vizinhos do vetor ficam na mesma linha de cache -> threads diferentes
        // disputavam a mesma linha ("false sharing") e tudo ficava lento.
        std::string s((fim - ini) * 11, ' ');
        char* pos = s.data();
        for (uint64_t i = ini; i < fim; i++) {
            x = (x * x) % M;                   // mesma recorrência da versão sequencial
            pos = escreve_numero(pos, x);
        }
        s.resize(pos - s.data());               // descarta o espaço que sobrou
        saida[b] = std::move(s);               // só no fim guarda no vetor
    }

    // Escrita em ordem (parte sequencial).
    for (uint64_t b = 0; b < nblocos; b++)
        fwrite(saida[b].data(), 1, saida[b].size(), stdout);
    putchar('\n');
    fflush(stdout);

    double fim = omp_get_wtime();
    fprintf(stderr, "tempo: %.6f s (threads: %d)\n", fim - inicio, omp_get_max_threads());
    return 0;
}
