# Opt6 — ARM64EC + NEON integrado

O código C++ já inclui as rotinas ARM; não há transformação durante o build.
GitHub Actions: workflow **DXVK WCP (Opt6 ARM)**, gera WCP x86/x64 e ARM64EC
separadamente. Para build local Linux com LLVM-MinGW UCRT 20260616 no PATH,
Meson, Ninja, glslangValidator e zstd:

    bash tools/opt5-arm/build.sh . all

Saída: `opt6-output/*.wcp`. O empacotador usa licenças do próprio repositório,
sem precisar de WCP anterior, e recusa DLLs de arquitetura incorreta.
O log informa CPU compilada e NEON. VMA e GPLAsync mantêm as opções anteriores.

ARM64EC: VMA, DXBC/DXSO, pipelines, descritores, comandos, hashes, cache,
descompressão de shaders e threads executam código ARM64, se carregados em
Wine/Proton ARM64EC compatível. O syswow64 continua x86. O transporte híbrido
em `tools/opt5-arm/hybrid` é apenas um protótipo independente, não um backend D3D9.

NEON explícito: vetores float/matrizes, comparação de memória, popcount via
builtin, empacotamento de texturas, vértices/índices e uploads selecionados.
Conversões de formato já feitas por shaders Vulkan ficam na GPU.
O3; LTO opcional (`OPT5_LTO=true`); sem fast-math. O ganho real depende de testes.

Teste local: `c++ -std=c++17 -O2 tools/opt6-arm/test.cpp -o /tmp/neon-test && /tmp/neon-test`.
CI também executa o teste ARM64 Linux via QEMU; isso não substitui o teste das
DLLs ARM64EC no dispositivo. Não há WCP compilado neste patch.
