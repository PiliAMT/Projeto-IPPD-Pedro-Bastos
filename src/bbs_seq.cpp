// Blum Blum Shub - versão SEQUENCIAL (baseline)
//
// Baseada em original/bbs.cpp. Mesmo algoritmo: x(i) = x(i-1)^2 mod M, com M = p*q.
// Mudanças em relação ao original:
//   1) A saída é montada num buffer de texto e escrita de uma vez só
//      (igual à versão paralela, para a comparação de tempo ser justa).
//   2) Mede o tempo de execução e imprime no stderr.
//   3) Exige M < 2^32, para que x*x caiba em 64 bits (sem overflow).
//
// Entrada (stdin):  <seed> <p> <q> <N>
// Saída   (stdout): os N números separados por espaço (com espaço no final, como no original)

#include <cstdio>
#include <cstdint>
#include <string>
#include <charconv>
#include <chrono>

// Escreve x como texto na posição p, seguido de um espaço.
// Retorna a posição logo depois do que foi escrito.
static char* escreve_numero(char* p, uint64_t x)
{
    p = std::to_chars(p, p + 10, x).ptr;   // x < 2^32 tem no máximo 10 dígitos
    *p++ = ' ';
    return p;
}

int main()
{
    uint64_t seed, p, q, n;
    if (scanf("%lu %lu %lu %lu", &seed, &p, &q, &n) != 4) {
        fprintf(stderr, "erro: entrada deve ser <seed> <p> <q> <N>\n");
        return 1;
    }

    auto inicio = std::chrono::steady_clock::now();

    uint64_t M = p * q;
    if (M >= (1ULL << 32) || seed >= M) {
        fprintf(stderr, "erro: exige p*q < 2^32 e seed < p*q\n");
        return 1;
    }

    std::string saida(n * 11, ' ');  // cada número tem no máximo 10 dígitos + espaço
    char* pos = saida.data();

    uint64_t x = seed;
    for (uint64_t i = 0; i < n; i++) {
        x = (x * x) % M;           // a recorrência do BBS: depende do valor anterior
        pos = escreve_numero(pos, x);
    }

    fwrite(saida.data(), 1, pos - saida.data(), stdout);
    putchar('\n');
    fflush(stdout);

    auto fim = std::chrono::steady_clock::now();
    fprintf(stderr, "tempo: %.6f s\n", std::chrono::duration<double>(fim - inicio).count());
    return 0;
}
