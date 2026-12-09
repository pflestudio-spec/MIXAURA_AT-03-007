# Mix Aura Auto Tune 007 — Auditoria de áudio em tempo real

Data: 08/12/2026

Escopo: auditoria anterior do motor DSP. O licenciamento descrito neste relatório foi posteriormente substituído pelo cliente HTTPS remoto documentado em `AUDITORIA_LICENCA.md`.

## Correções feitas

1. **Alocação tardia na construção de escalas** — `ScaleQuantizer::buildMask()` era chamado por `TuneEngine::setSettings()`, executado em `processBlock()`. A tabela de intervalos era um conjunto de `std::vector` estáticos, que podia alocar memória na primeira chamada no callback. Foi substituída por uma tabela `constexpr` de tamanho fixo em memória somente de leitura.
2. **SDK de licenciamento fora da thread de áudio** — `processBlock()` consultava `license->isLicensed()` diretamente. Agora o processor recebe alterações por `juce::ChangeListener` em contexto não pertencente ao callback e publica o estado em `std::atomic<bool>`. O callback lê somente esse snapshot lock-free. Há `static_assert` para atomic bool/float/int lock-free na plataforma de compilação.
3. **Latência do caminho sem licença** — o retorno antecipado anterior deixava o sinal seco sem atraso, embora o plugin anunciasse aproximadamente 41 ms ao host. Foi criado `TuneEngine::processDry()`, que usa o buffer de atraso pré-alocado e preserva o mesmo atraso do caminho processado. Na mudança de estado da licença, o estado de pitch/PSOLA é reinicializado para não reaproveitar grãos antigos, preservando o buffer de atraso seco e fazendo o caminho processado aquecer antes do crossfade.
4. **Tamanhos variáveis de bloco** — o motor processa amostra a amostra e não dimensiona buffers com base em `numSamples` dentro do callback. `prepareToPlay()` aloca as estruturas necessárias antes da execução em tempo real.
5. **Latência reportada** — `setLatencySamples()` recebe o atraso do shifter PSOLA. O teste de impulso mediu o atraso efetivo do caminho processado em bypass e do caminho seco sem licença; ambos coincidiram exatamente com o valor reportado.

## Resultados dos testes executados

- `OfflineTest`: 64 linhas de verificação PASS; todos os testes passaram.
- `AudioQualityTest`: 40 linhas de verificação PASS; todos os testes passaram.
- `RealtimeSafetyTest`: zero alocações `new/new[]` após `prepareToPlay`, incluindo a primeira chamada a `setSettings()`, o reset na transição de licença e blocos de 1, 17, 32, 64, 127, 256, 512, 1024 e 2048 amostras. Também verifica continuidade de áudio ao alternar da saída seca para o caminho processado.
- Teste de impulso a 48 kHz: atraso reportado e medido = **1968 amostras / 41,00 ms**.
- Teste ASan/UBSan do `RealtimeSafetyTest`: passou sem erro de memória ou comportamento indefinido. O teste de transição registrou descontinuidade de apenas 0,00573 (seno de 220 Hz, amplitude 0,2), sem queda para silêncio.
- Medida offline de CPU do conjunto de teste: aproximadamente **3,2% de um núcleo** para áudio estéreo a 48 kHz, neste ambiente. É uma referência comparativa, não garantia de CPU em qualquer computador/DAW.

## Constatações e limites

- **Locks/mutexes:** não foram encontrados mutexes, `ScopedLock`, `CriticalSection`, `lock_guard` ou `unique_lock` nos caminhos DSP auditados. Os buffers YIN/PSOLA/ring são alocados em `prepareToPlay`; `ScaleQuantizer` agora não faz alocação tardia. A consulta de autorização permanece fora do callback; o código atual usa um cliente HTTPS dedicado e um snapshot `std::atomic<bool>`.
- **Prioridade do áudio:** o plugin não altera prioridade de thread. A prioridade e o agendamento da thread de áudio pertencem ao FL Studio/host; o plugin não deve tentar elevar a prioridade por conta própria.
- **SIMD:** não há SIMD explícito nem paralelização de blocos. O caminho permanece escalar de propósito: a detecção YIN, os suavizadores e o estado de PSOLA dependem de amostras anteriores; o overlap-add também tem dependências de escrita. Não foi introduzido SIMD sem benchmark e teste de equivalência que provem ausência de alteração de afinação/timbre.
- **Formantes:** o deslocamento usa TD-PSOLA e janelas sincronizadas ao período, que preservam o envelope espectral do grão; o modo `Follows Pitch` permite que o fator de formante acompanhe a afinação. Não existe um rastreador/formant filter independente baseado em LPC neste código. Não foi adicionado um filtro artificial sem validação auditiva com vozes reais, pois isso poderia piorar o timbre.
- **Resposta de afinação:** o código já possui `Retune Speed`, `Note Transition`, `Humanize`, preservação/escala de vibrato, mediana de três estimativas e histerese de nota. Os testes sintéticos cobrem transições, vibrato, respiração e notas curtas; ainda falta validação auditiva com gravações de voz reais.
- **Latência:** a latência fixa é aproximadamente **41 ms** em 44,1/48/96 kHz. O host recebe o valor em amostras correto. O atraso pode ser perceptível para monitoramento ao vivo, mesmo com compensação de atraso de plugin (PDC) na reprodução.
- **Validação do plugin:** os testes de DSP foram compilados e executados com GCC no ambiente disponível. O VST3 completo ainda precisa de build Windows/MSVC e validação `pluginval`/FL Studio. Portanto, este relatório não declara que a versão Windows foi compilada ou testada dentro do FL Studio.
