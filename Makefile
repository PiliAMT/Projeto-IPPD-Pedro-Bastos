CXX      = g++
CXXFLAGS = -O3 -std=c++17 -Wall

all: bin/bbs_original bin/bbs_seq bin/bbs_par

# Código original da maratona (compilado com g++ em vez de icpc)
bin/bbs_original: original/bbs.cpp
	@mkdir -p bin
	$(CXX) -O3 -w $< -o $@

bin/bbs_seq: src/bbs_seq.cpp
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< -o $@

bin/bbs_par: src/bbs_par.cpp
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) -fopenmp $< -o $@

# Verifica se as versões produzem exatamente a mesma saída
test: all
	./scripts/testa.sh

clean:
	rm -rf bin saidas

.PHONY: all test clean
